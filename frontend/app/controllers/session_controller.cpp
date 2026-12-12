#include "session_controller.hpp"
#include <QQmlEngine>
#include "golarion/play/display_name.hpp"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtConcurrentRun>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QSaveFile>
#include <QScopeGuard>
#include <QUuid>

#include <chrono>
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace
{
    using namespace golarion::play;
    constexpr quint16 defaultPort = 42500;
    constexpr qint64 maximumCampaignFileSize = 128 * 1024;

    QJsonObject readCampaignData(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > maximumCampaignFileSize) return {};
        return QJsonDocument::fromJson(file.readAll()).object();
    }

    bool writeCampaignData(const QString &path, const QJsonObject &data)
    {
        const auto bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
        if (bytes.size() > maximumCampaignFileSize) return false;
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
            return false;
        return file.write(bytes) == bytes.size() && file.commit();
    }

    QString normalizedCode(const SessionCode &code)
    {
        const auto value = code.value();
        return QString::fromLatin1(value.data(), static_cast<qsizetype>(value.size()));
    }

    SessionCode campaignCode(const QJsonObject &data)
    {
        return SessionCode(data.value(QStringLiteral("code")).toString().toStdString());
    }

    QString hostedLockPath(const QDir &directory)
    {
        // Keep the lock beside the campaign so the whole directory can be moved on Windows.
        return directory.absolutePath() + QStringLiteral(".hosting.lock");
    }

    QString rejectionMessage(ProtocolErrorCode code)
    {
        switch (code)
        {
            case ProtocolErrorCode::InvalidSessionCode: return SessionController::tr("Il codice della sessione non è valido.");
            case ProtocolErrorCode::InvalidUserToken: return SessionController::tr("L’host non riconosce l’iscrizione a questa campagna.");
            case ProtocolErrorCode::Forbidden: return SessionController::tr("L’host ha negato l’accesso.");
            case ProtocolErrorCode::AdmissionFailed: return SessionController::tr("L’host non ha potuto completare l’ingresso.");
            default: return SessionController::tr("L’host ha rifiutato l’ingresso o inviato una risposta non valida.");
        }
    }

    QString connectionError(const std::system_error &error)
    {
        if (error.code() == std::errc::timed_out)
            return SessionController::tr("L’host non ha risposto in tempo.");
        return SessionController::tr("Impossibile collegarsi all’host. Controlla indirizzo IP e porta.");
    }

    QStringList invitationAddresses(int port)
    {
        QStringList tailscale;
        QStringList other;
        for (const auto &networkInterface : QNetworkInterface::allInterfaces())
        {
            const auto flags = networkInterface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp) || flags.testFlag(QNetworkInterface::IsLoopBack)) continue;

            const bool isTailscale = networkInterface.humanReadableName().contains(QStringLiteral("tailscale"), Qt::CaseInsensitive)
                || networkInterface.name().contains(QStringLiteral("tailscale"), Qt::CaseInsensitive);
            auto &addresses = isTailscale ? tailscale : other;
            for (const auto &entry : networkInterface.addressEntries())
            {
                const auto ip = entry.ip();
                if (ip.protocol() == QAbstractSocket::IPv4Protocol && ip.toIPv4Address() != 0 && !ip.isLoopback())
                    addresses.append(QStringLiteral("%1:%2").arg(ip.toString()).arg(port));
            }
        }
        tailscale.sort();
        other.sort();
        tailscale.append(other);
        tailscale.removeDuplicates();
        if (tailscale.isEmpty()) tailscale.append(QStringLiteral("127.0.0.1:%1").arg(port));
        return tailscale;
    }
}

SessionController::SessionController(QString campaignDirectory, std::function<bool(const QString &)> moveToTrash)
    : campaignDirectory_(std::move(campaignDirectory)),
      moveToTrash_(moveToTrash ? std::move(moveToTrash) : [](const QString &path) { return QFile::moveToTrash(path); })
{
    loadCampaigns();
    connect(this, &SessionController::currentRoomChanged, this, &SessionController::refreshTokenSubscriptions);
    subscription_ = session_.subscribe([this](SessionEvent event) {
        QMetaObject::invokeMethod(this, [this, event] {
            switch (event)
            {
                case SessionEvent::LibraryListUpdated: refreshSheetList(); break;
                case SessionEvent::OpenSheetsUpdated: refreshOpenSheets(); break;
                case SessionEvent::AudioUpdated: refreshAudio(); break;
                case SessionEvent::RoomsUpdated:
                    emit currentRoomChanged();
                    break;
                case SessionEvent::PermissionsUpdated:
                    updateManagementPermissions(session_.toView<SessionSection::Permissions>().value_or(PermissionSet{}));
                    refreshParticipants();
                    break;
                case SessionEvent::ParticipantsUpdated: refreshParticipants(); break;
                case SessionEvent::ConnectionUpdated: handleConnectionUpdate(); break;
                case SessionEvent::CommandCompleted: handleReplies(); break;
            }
        }, Qt::QueuedConnection);
    });
}

SessionController::~SessionController()
{
    session_.unsubscribe(subscription_);
    // Hosting starts asynchronously and may still be connecting the local client.
    if (hostingReply_.valid()) hostingReply_.wait();
    session_.disconnectFromHost();
}

void SessionController::refreshSheetList()
{
    // Read the current connection, never a snapshot captured by an old queued notification.
    auto current = session_.toView<SessionSection::Library>();
    if (sheetList_ == current) return;
    sheetList_ = std::move(current);
    emit sheetListChanged();
}

int SessionController::presetMask(const QString &preset) const
{
    if (preset == "spectator") return static_cast<int>(permissionsForPreset(PermissionPreset::Spectator).toMask());
    if (preset == "player") return static_cast<int>(permissionsForPreset(PermissionPreset::Player).toMask());
    if (preset == "master") return static_cast<int>(permissionsForPreset(PermissionPreset::Master).toMask());
    return 0;
}

QVariantMap SessionController::capabilities() const
{
    const auto &p = permissions_;
    return {{"browse", p.hasAny(Permission::ObserveRooms | Permission::NavigateRooms | Permission::ManageRooms | Permission::MoveParticipants)},
            {"navigate", p.hasAll(Permission::NavigateRooms)}, {"moveUsers", p.hasAll(Permission::MoveParticipants)},
            {"editLayers", QVariantList{p.hasAll(Permission::EditMapLayer), p.hasAll(Permission::EditMasterLayer), p.hasAll(Permission::EditPlayerLayer)}},
            {"draw", p.hasAll(Permission::DrawRoom)}, {"addText", p.hasAll(Permission::AddRoomText)},
            {"movePieces", p.hasAll(Permission::MovePlayerPieces)}, {"importAudio", p.hasAll(Permission::ImportAudio)}};
}

void SessionController::updateManagementPermissions(PermissionSet permissions)
{
    if (permissions != permissions_) {
        permissions_ = permissions;
        observedRoom_.clear();
        emit capabilitiesChanged();
        emit currentRoomChanged();
    }
    const bool audio = permissions.hasAll(Permission::ManageAudio);
    if (audio != canManageAudio_) { canManageAudio_ = audio; emit canManageAudioChanged(); }
    const bool imports = permissions.hasAll(Permission::ImportImages);
    if (imports != canImportImages_) { canImportImages_ = imports; emit canImportImagesChanged(); }
    const bool rooms = permissions.hasAll(Permission::ManageRooms);
    if (rooms != canManageRooms_)
    {
        canManageRooms_ = rooms;
        emit canManageRoomsChanged();
    }
    const bool allowed = permissions.hasAll(Permission::ManageSheets);
    if (canManageSheets_ == allowed) return;
    canManageSheets_ = allowed;
    emit canManageSheetsChanged();
}

void SessionController::openSessionSheet(const QString &id)
{
    pollSheetRequests();
    windowIds_.insert(id);
    if (auto it = sheetPresenters_.find(id); it != sheetPresenters_.end() &&
        std::none_of(sheetRequests_.begin(), sheetRequests_.end(), [&](const auto &r) { return r.id == id && r.operation == SheetOperation::Close; })) {
        emit sessionSheetReady(id, it->second);
        return;
    }
    requestSheet(id, true);
}

void SessionController::closeSessionSheet(const QString &id)
{
    windowIds_.remove(id);
    if (tokenIds_.contains(id)) emit sessionSheetRemoved(id);
    else requestSheet(id, false);
}

void SessionController::requestSheet(const QString &id, bool open)
{
    const auto op = open ? SheetOperation::Open : SheetOperation::Close;
    for (auto it = sheetRequests_.rbegin(); it != sheetRequests_.rend(); ++it)
        if (it->id == id && it->operation != SheetOperation::Edit) {
            if (it->operation == op) return;
            break;
        }
    try { sheetRequests_.push_back({id, op, open ? session_.openSheet(id.toStdString()) : session_.closeSheet(id.toStdString())}); }
    catch (const std::exception &) { setErrorMessage(tr("Richiesta sulla scheda non riuscita.")); }
}

void SessionController::refreshTokenSubscriptions()
{
    QSet<QString> next;
    const auto room = currentRoom();
    if (room.isEmpty()) {
        windowIds_.clear();
        if (!tokenIds_.isEmpty()) { tokenIds_.clear(); emit tokenSheetsChanged(); }
        return;
    }
    for (const auto &item : room.value("images").toList()) {
        const auto id = item.toMap().value("sheetId").toString();
        if (!id.isEmpty()) next.insert(id);
    }
    if (next == tokenIds_) return;
    const auto previous = std::exchange(tokenIds_, next);
    for (const auto &id : next - previous) if (!windowIds_.contains(id)) requestSheet(id, true);
    for (const auto &id : previous - next) if (!windowIds_.contains(id)) requestSheet(id, false);
    emit tokenSheetsChanged();
}

QVariantMap SessionController::tokenSheets() const
{
    QVariantMap result;
    for (const auto &id : tokenIds_)
        if (const auto it = sheetPresenters_.find(id); it != sheetPresenters_.end() && it->second->sessionWritable())
            result.insert(id, QVariant::fromValue(it->second));
    return result;
}

void SessionController::refreshOpenSheets()
{
    const auto views = session_.toView<SessionSection::OpenSheets>();
    for (auto it = sheetPresenters_.begin(); it != sheetPresenters_.end();)
    {
        if (views.contains(it->first.toStdString())) { ++it; continue; }
        emit sessionSheetRemoved(it->first);
        if (std::none_of(sheetRequests_.begin(), sheetRequests_.end(), [&](const auto &r) { return r.id == it->first && r.operation == SheetOperation::Open; }))
            windowIds_.remove(it->first);
        it->second->deleteLater();
        it = sheetPresenters_.erase(it);
    }
    for (const auto &[key, entry] : views)
    {
        const auto id = QString::fromStdString(key);
        auto [it, created] = sheetPresenters_.try_emplace(id, nullptr);
        if (created)
        {
            auto *presenter = it->second = new SheetController(this);
            presenter->setSessionSubmitter([this, presenter, id](nlohmann::json changes, nlohmann::json fallback) {
                if (!presenter->sessionWritable()) return;
                try
                {
                    sheetRequests_.push_back({id, SheetOperation::Edit, session_.updateSheet(id.toStdString(), std::move(changes)), std::move(fallback), presenter});
                }
                catch (const std::exception &) { presenter->reportSessionError(tr("Impossibile inviare la modifica.")); }
            });
        }
        it->second->presentSessionSheet(entry.replica, entry.access == LibraryAccess::Write);
        if (created && windowIds_.contains(id)) emit sessionSheetReady(id, it->second);
    }
    emit tokenSheetsChanged();
}

void SessionController::pollSheetRequests()
{
    // Notifying a presenter may synchronously enqueue another edit from QML.
    std::vector<SheetRequest> completed;
    std::erase_if(sheetRequests_, [&](auto &r) {
        if (r.reply.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
        completed.push_back(std::move(r));
        return true;
    });
    for (auto &r : completed)
    {
        try {
            try
            {
                const auto reply = r.reply.get();
                if (r.operation == SheetOperation::Edit && r.sender)
                {
                    if (reply.at("id") != r.id.toStdString() || !reply.at("results").is_array())
                        throw std::invalid_argument("Invalid sheet update reply");
                    r.sender->presentSessionUpdateResults(reply.at("results"));
                }
            }
            catch (const ProtocolError &error)
            {
                // Retry a rejected equipment swap without the optional relocation.
                // Never replay on timeout, disconnect or an ambiguous failure.
                if (error.code() != ProtocolErrorCode::InvalidRequest || !r.fallback.is_array()) throw;
                r.reply = session_.updateSheet(r.id.toStdString(), std::exchange(r.fallback, nullptr));
                sheetRequests_.push_back(std::move(r));
            }
        }
        catch (const std::exception &)
        {
            if (r.operation == SheetOperation::Open) windowIds_.remove(r.id);
            const auto message = tr("Richiesta sulla scheda non riuscita. Verifica la connessione e i permessi.");
            if (const auto it = sheetPresenters_.find(r.id); it != sheetPresenters_.end() && windowIds_.contains(r.id)) it->second->reportSessionError(message);
            else setErrorMessage(message);
        }
    }
}

void SessionController::importSessionImage(const QUrl &file, const QString &folderId)
{
    importSessionMedia(file, folderId, false);
}

void SessionController::importSessionAudio(const QUrl &file, const QString &folderId)
{
    importSessionMedia(file, folderId, true);
}

void SessionController::importSessionMedia(const QUrl &file, const QString &folderId, bool audio)
{
    if (!(audio ? permissions_.hasAll(Permission::ImportAudio) : canImportImages_) || !file.isLocalFile()) return;
    if (mediaReply_) { setErrorMessage(tr("È già in corso un’importazione.")); return; }
    try
    {
        const auto path = QFileInfo(file.toLocalFile()).filesystemFilePath();
        const auto folder = folderId.isEmpty() ? std::nullopt : std::optional(folderId.toStdString());
        auto reply = audio ? session_.importAudio(path, folder) : session_.importImage(path, folder);
        auto *watcher = new QFutureWatcher<bool>(this);
        mediaReply_ = watcher;
        connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher] {
            watcher->deleteLater();
            if (watcher != mediaReply_) return; // Left the campaign while uploading.
            mediaReply_ = nullptr;
            if (!watcher->result()) setErrorMessage(tr("Importazione non riuscita. Verifica il formato, il limite di 64 MiB e il permesso di importazione."));
        });
        watcher->setFuture(QtConcurrent::run([reply = std::move(reply)]() mutable {
            try { reply.get(); return true; } catch (const std::exception &) { return false; }
        }));
        clearError();
    }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile avviare l’importazione del file.")); }
}

void SessionController::createSessionSheet(const QString &name, const QString &folderId) { requestSheetCreation(name, folderId, false); }
void SessionController::createSessionFolder(const QString &name, const QString &parentId) { requestSheetCreation(name, parentId, true); }

void SessionController::requestSheetCreation(const QString &name, const QString &parentId, bool folder)
{
    if (name.trimmed().isEmpty()) { setErrorMessage(tr("Inserisci un nome.")); return; }
    const auto parent = parentId.isEmpty() ? std::nullopt : std::optional(parentId.toStdString());
    const auto kind = folder ? LibraryCreateKind::Folder : LibraryCreateKind::Sheet;
    submitSheetTreeCommand([&] { return session_.createLibraryEntry(kind, name.trimmed().toStdString(), parent); });
}

void SessionController::duplicateSessionSheet(const QString &id)
{
    if (!id.isEmpty()) submitSheetTreeCommand([&] { return session_.duplicateLibrarySheet(id.toStdString()); });
}

void SessionController::deleteSessionEntry(const QString &id)
{
    if (!id.isEmpty()) submitSheetTreeCommand([&] { return session_.deleteLibraryEntry(id.toStdString()); });
}

void SessionController::moveSessionEntry(const QString &id, const QString &folderId)
{
    submitSheetTreeCommand([&] { return session_.moveLibraryEntry(id.toStdString(), folderId.isEmpty() ? std::nullopt : std::optional(folderId.toStdString())); });
}

void SessionController::setSessionLibraryAccess(const QString &id, const QString &userId, LibraryAccessChoice access)
{
    std::optional<LibraryAccess> level;
    switch (access)
    {
    case LibraryAccessChoice::ReadOnly: level = LibraryAccess::Read; break;
    case LibraryAccessChoice::ReadWrite: level = LibraryAccess::Write; break;
    case LibraryAccessChoice::Revoke: level = std::nullopt; break;
    default: setErrorMessage(tr("Seleziona un accesso valido.")); return;
    }
    submitSheetTreeCommand([&] { return session_.setLibraryAccess(id.toStdString(), userId.toStdString(), level); });
}

void SessionController::submitSheetTreeCommand(const std::function<std::future<nlohmann::json>()> &request)
{
    if (!session_.toView<SessionSection::Permissions>().value_or(PermissionSet{}).hasAll(Permission::ManageSheets))
    {
        setErrorMessage(tr("Non hai il permesso di gestire le schede."));
        return;
    }
    try
    {
        sheetTreeReplies_.push_back(request());
        clearError();
    }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile inviare la modifica all’albero delle schede.")); }
}

void SessionController::pollSheetTreeEdits()
{
    using namespace std::chrono_literals;
    bool failed = false;
    std::erase_if(sheetTreeReplies_, [&failed](auto &reply) {
        if (reply.wait_for(0ms) != std::future_status::ready) return false;
        try { reply.get(); }
        catch (const std::exception &) { failed = true; }
        return true;
    });
    if (failed) setErrorMessage(tr("La modifica alle schede della partita non è riuscita. Verifica la connessione e i permessi."));
}

void SessionController::createRoom(const QString &name, int columns, int rows)
{
    const auto trimmed = name.trimmed();
    if (!canManageRooms_ || trimmed.isEmpty() || columns < 1 || rows < 1) return;
    try
    {
        roomEditReplies_.push_back(session_.createRoom(trimmed.toStdString(), columns, rows));
        clearError();
    }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile inviare la richiesta di creazione.")); }
}

void SessionController::refreshAudio()
{
    const auto mix = session_.toView<SessionSection::Audio>();
    QStringList ids;
    QVariantMap states;
    if (mix) for (const auto &t : *mix) {
        auto id = QString::fromStdString(t.id);
        auto &out = outputs_[id];
        if (!out) { out = std::make_unique<RoomAudioOutput>(); QQmlEngine::setObjectOwnership(out.get(), QQmlEngine::CppOwnership); }
        out->update(t);
        ids.append(id);
        states[id] = QVariantMap{{"name",QString::fromStdString(t.name)},{"loop",t.loop},{"playing",t.playback && !t.playback->paused},
            {"paused",t.playback && t.playback->paused},{"output",QVariant::fromValue(static_cast<QObject *>(out.get()))}};
    }
    const bool changed = ids != audioIds_;
    audioIds_ = ids; audioStates_ = states;
    if (changed) emit audioTrackIdsChanged();
    emit audioChanged();
    std::erase_if(outputs_,[&](const auto &entry){return !ids.contains(entry.first);});
}

void SessionController::controlAudio(const QString &id, AudioCommand command, qint64 value, const QString &target)
{
    if (!canManageAudio_ || !outputs_.contains(id)) return;
    try {
        PlaybackAction action;
        switch (command) {
            case AudioCommand::Play: action = PlaybackAction::Play; break;
            case AudioCommand::Pause: action = PlaybackAction::Pause; break;
            case AudioCommand::Stop: action = PlaybackAction::Stop; break;
            case AudioCommand::Seek: action = PlaybackAction::Seek; break;
            case AudioCommand::Loop: action = PlaybackAction::Loop; break;
            case AudioCommand::Remove: action = PlaybackAction::Remove; break;
            case AudioCommand::ReplaceTarget: action = PlaybackAction::ReplaceTarget; break;
            default: return;
        }
        roomEditReplies_.push_back(session_.controlAudio(id.toStdString(),action,outputs_.at(id)->duration(),value,value!=0,target.toStdString()));
        clearError();
    } catch (const std::exception &) { setErrorMessage(tr("Impossibile controllare l’audio.")); }
}

void SessionController::insertAudio(const QString &asset, InsertMode mode, const QString &target)
{
    if (!canManageAudio_) return;
    try {
        roomEditReplies_.push_back(session_.insertAudio(asset.toStdString(), mode==InsertMode::Solo?AudioInsert::Solo:mode==InsertMode::Add?AudioInsert::Add:AudioInsert::Replace,target.toStdString()));
        clearError();
    } catch (const std::exception &) { setErrorMessage(tr("Impossibile aggiungere la traccia.")); }
}

void SessionController::deleteRoom(const QString &name)
{
    if (!canManageRooms_ || name.isEmpty() || name == QStringLiteral("home")) return;
    try
    {
        roomEditReplies_.push_back(session_.deleteRoom(name.toStdString()));
        clearError();
    }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile inviare la richiesta di eliminazione.")); }
}

void SessionController::moveSelfToRoom(const QString &room)
{
    if (room.isEmpty() || room == currentRoom().value("name").toString()) return;
    if (!permissions_.hasAll(Permission::NavigateRooms)) {
        const auto rooms = session_.toView<SessionSection::Rooms>();
        if (rooms && std::ranges::find(rooms->rooms, room.toStdString(), &Room::name) != rooms->rooms.end()) {
            observedRoom_ = room;
            emit currentRoomChanged();
        }
        return;
    }
    const auto user = session_.toView<SessionSection::Connection>().userId;
    if (!user) return;
    try {
        roomEditReplies_.push_back(session_.moveUserToRoom(*user, room.toStdString()));
        clearError();
    } catch (const std::exception &) { setErrorMessage(tr("Impossibile entrare nella stanza.")); }
}

void SessionController::movePartyToRoom(const QString &room)
{
    if (!permissions_.hasAll(Permission::MoveParticipants) || room.isEmpty()) return;
    const auto actor = session_.toView<SessionSection::Connection>().userId;
    const auto rooms = session_.toView<SessionSection::Rooms>();
    if (!actor || !rooms || !rooms->userRooms) return;
    clearError();
    const auto destination = room.toStdString();
    for (const auto &[user, current] : *rooms->userRooms)
    {
        const auto id = QString::fromStdString(user);
        if (current == destination || user == *actor || playerPins_.contains(id) || std::ranges::any_of(playerMoves_, [&](const auto &move) { return move.id == id; })) continue;
        try { roomEditReplies_.push_back(session_.moveUserToRoom(user, destination)); }
        catch (const std::exception &) { setErrorMessage(tr("Non è stato possibile spostare tutti i giocatori.")); }
    }
}

void SessionController::movePlayerToRoom(const QString &userId, const QString &room, bool rejoinParty)
{
    if (!permissions_.hasAll(Permission::MoveParticipants) || room.isEmpty()) return;
    const auto actor = session_.toView<SessionSection::Connection>().userId;
    const auto target = userId.toStdString();
    if (!actor || target == *actor) return;
    const auto players = session_.toView<SessionSection::Participants>();
    if (!players || std::ranges::none_of(players->participants, [&](const auto &p) { return p.userId == target; })) return;
    try {
        playerMoves_.push_back({userId, rejoinParty, session_.moveUserToRoom(target, room.toStdString())});
        clearError();
    } catch (const std::exception &) { setErrorMessage(tr("Impossibile spostare il giocatore.")); }
}

void SessionController::expandRoom(const QString &room, const QString &side, int count)
{
    if (!canManageRooms_ || count < 1 || room.isEmpty() || room != currentRoom().value("name").toString()) return;
    try
    {
        RoomSide edge;
        if (side == "top") edge = RoomSide::Top;
        else if (side == "right") edge = RoomSide::Right;
        else if (side == "bottom") edge = RoomSide::Bottom;
        else if (side == "left") edge = RoomSide::Left;
        else { setErrorMessage(tr("Seleziona un lato valido.")); return; }
        roomEditReplies_.push_back(session_.expandRoom(room.toStdString(), edge, count));
        clearError();
    }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile inviare la richiesta di espansione.")); }
}

QVariantList SessionController::visibleRooms() const
{
    QVariantList rooms;
    if (const auto list = session_.toView<SessionSection::Rooms>())
        for (const auto &room : list->rooms)
            rooms.append(QVariantMap{{"name", QString::fromStdString(room.name)},

                                     {"columns", qint64(room.right) - room.left + 1},
                                     {"rows", qint64(room.bottom) - room.top + 1}});
    return rooms;
}

QVariantMap SessionController::userRooms() const
{
    QVariantMap result;
    const auto list = session_.toView<SessionSection::Rooms>();
    if (list && list->userRooms)
        for (const auto &[user, room] : *list->userRooms)
            result.insert(QString::fromStdString(user), QString::fromStdString(room));
    return result;
}

int SessionController::keyboardModifiers() const
{
    return QGuiApplication::keyboardModifiers().toInt();
}

QVariantMap SessionController::currentRoom() const
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list) return {};
    const auto observed = std::ranges::find(list->rooms, observedRoom_.toStdString(), &Room::name);
    const auto &room = observed == list->rooms.end() ? list->currentRoom() : *observed;
    QVariantList images;
    for (const auto &image : room.images) {
        const auto file = list->imageFiles.find(image.imageId);
        images.append(QVariantMap{{"sheetId", QString::fromStdString(image.writableSheetId.value_or(""))}, {"layer", static_cast<int>(image.layer)}, {"placementId", QString::fromStdString(image.placementId)}, {"width", image.width}, {"height", image.height}, {"angle", image.angle}, {"flipped", image.flipped}, {"x", image.x}, {"y", image.y}, {"source", file == list->imageFiles.end() ? QUrl{} : QUrl::fromLocalFile(QString::fromStdU16String(file->second->u16string()))}});
        if (image.token) {
            const auto &t = *image.token;
            QVariantMap token{{"name", QString::fromStdString(t.name)}, {"showName", t.showName}, {"showHealth", t.showHealth}, {"linked", t.linked}};
            if (const auto &h = t.health)
                token.insert("health", QVariantMap{{"max",h->maximum},{"current",h->current},{"temporary",QVariantMap{{"total",h->temporary}}},{"nonLethal",h->nonLethal}});
            auto row = images.last().toMap();
            row.insert("token", token);
            images.last() = row;
        }
    }
    QVariantList annotations;
    for (const auto &a : room.annotations) {
        QVariantList points;
        for (auto pt : a.points) points.append(QPointF(pt.x, pt.y));
        annotations.append(QVariantMap{{"id",QString::fromStdString(a.id)}, {"layer",static_cast<int>(a.layer)}, {"isText",a.kind == AnnotationKind::Text},
                                      {"color",QString::fromStdString(a.color)}, {"text",QString::fromStdString(a.text)}, {"size",a.kind == AnnotationKind::Text ? a.textSize : a.strokeWidth}, {"aspect",a.textAspect}, {"points",points}});
    }
    return {{"annotations", annotations}, {"name", QString::fromStdString(room.name)}, {"assigned", room.name == list->currentRoom().name}, {"left", room.left}, {"right", room.right},
            {"top", room.top}, {"bottom", room.bottom},
            {"images", images}, {"imageLoadFailed", !list->unavailableImages.empty()}};
}

QVariantMap SessionController::sheetList() const
{
    if (!sheetList_) return {};
    QVariantList folders, sheets;
    for (const auto &folder : sheetList_->folders)
        folders.append(QVariantMap{{"id", QString::fromStdString(folder.id)}, {"name", QString::fromStdString(folder.name)},
            {"parentId", folder.parentId ? QVariant(QString::fromStdString(*folder.parentId)) : QVariant{}}});
    for (const auto &sheet : sheetList_->sheets)
        sheets.append(QVariantMap{{"id", QString::fromStdString(sheet.id)}, {"name", QString::fromStdString(sheet.name)},
            {"folderId", sheet.folderId ? QVariant(QString::fromStdString(*sheet.folderId)) : QVariant{}}});
    QVariantList images;
    for (const auto &image : sheetList_->images)
        images.append(QVariantMap{{"id", QString::fromStdString(image.id)}, {"name", QString::fromStdString(image.name)}, {"pixelWidth", image.pixelWidth}, {"pixelHeight", image.pixelHeight},
            {"folderId", image.folderId ? QVariant(QString::fromStdString(*image.folderId)) : QVariant{}}});
    QVariantList audio;
    for (const auto &entry : sheetList_->audio)
        audio.append(QVariantMap{{"id", QString::fromStdString(entry.id)}, {"name", QString::fromStdString(entry.name)},
            {"folderId", entry.folderId ? QVariant(QString::fromStdString(*entry.folderId)) : QVariant{}}});
    return {{"folders", folders}, {"sheets", sheets}, {"images", images}, {"audio", audio}};
}

QVariantList SessionController::campaigns() const
{
    QVariantList result;
    for (const auto &campaign : campaigns_)
    {
        const auto view = campaign.toView();
        result.append(QVariantMap{
            {QStringLiteral("id"), QString::fromStdString(campaign.toData().id)},
            {QStringLiteral("name"), QString::fromStdString(view.name)},
            {QStringLiteral("address"), QString::fromStdString(view.address)},
            {QStringLiteral("code"), normalizedCode(view.code)}
        });
    }
    return result;
}

QVariantList SessionController::hostedCampaigns() const
{
    QVariantList result;
    for (const auto &campaign : hostedCampaigns_)
    {
        const auto data = campaign.toData();
        result.append(QVariantMap{
            {QStringLiteral("id"), QString::fromStdString(data.id)},
            {QStringLiteral("name"), QString::fromStdString(data.name)},
            {QStringLiteral("code"), data.code ? normalizedCode(*data.code) : QString{}}
        });
    }
    return result;
}

bool SessionController::busy() const { return pending_.has_value() || hostingReply_.valid(); }
QString SessionController::activeName() const { return activeName_; }
QString SessionController::errorMessage() const { return errorMessage_; }
bool SessionController::hostedCampaignOpen() const { return openHostedCampaign_.has_value(); }
int SessionController::hostingPort() const { return hosting_ ? hosting_->port : 0; }
QString SessionController::inviteCode() const { return openInviteCode_; }
QStringList SessionController::inviteEndpoints() const { return hosting_ ? hosting_->endpoints : QStringList{}; }
QVariantList SessionController::participants() const { return participants_; }
void SessionController::clearError() { setErrorMessage({}); }

void SessionController::copyInvitationText(const QString &text)
{
    if ((!openInviteCode_.isEmpty() && text == openInviteCode_) || (hosting_ && hosting_->endpoints.contains(text)))
        QGuiApplication::clipboard()->setText(text);
}

bool SessionController::createHostedCampaign(const QString &name)
{
    if (busy() || !activeName_.isEmpty()) return false;
    clearError();

    const auto title = name.trimmed();
    if (title.isEmpty())
    {
        setErrorMessage(tr("Inserisci il nome della campagna."));
        return false;
    }
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QDir directory(campaignDirectory_);
    if (campaignDirectory_.isEmpty() || !QDir().mkpath(campaignDirectory_) || !directory.mkdir(id))
    {
        setErrorMessage(tr("Impossibile creare la cartella della campagna."));
        return false;
    }
    const auto manifest = directory.filePath(id + QStringLiteral("/campaign.json"));
    std::optional<HostedCampaign> campaign;
    bool saved = false;
    try
    {
        campaign.emplace(HostedCampaignData{id.toStdString(), title.toStdString(), SessionCode::generate()});
        const auto data = campaign->toData();
        saved = writeCampaignData(manifest, {
            {QStringLiteral("name"), QString::fromStdString(data.name)},
            {QStringLiteral("code"), normalizedCode(*data.code)}
        });
    }
    catch (const std::exception &) {}
    if (!saved)
    {
        directory.rmdir(id);
        setErrorMessage(tr("Impossibile salvare la campagna su questo PC."));
        return false;
    }
    hostedCampaigns_.append(std::move(*campaign));
    emit hostedCampaignsChanged();
    return true;
}

bool SessionController::copyHostedCampaignName(const QString &id)
{
    const auto selectedId = id.toStdString();
    const auto campaign = std::find_if(hostedCampaigns_.cbegin(), hostedCampaigns_.cend(), [&](const HostedCampaign &entry)
    {
        return entry.toData().id == selectedId;
    });
    if (campaign == hostedCampaigns_.cend()) return false;

    QGuiApplication::clipboard()->setText(QString::fromStdString(campaign->toView().name));
    return true;
}

bool SessionController::trashHostedCampaign(const QString &id, const QString &confirmationName, const QString &code)
{
    clearError();
    if (busy() || !activeName_.isEmpty() || hosting_)
    {
        setErrorMessage(tr("Chiudi la campagna e ferma l’hosting prima di spostarla nel Cestino."));
        return false;
    }

    const auto selectedId = id.toStdString();
    const auto campaign = std::find_if(hostedCampaigns_.cbegin(), hostedCampaigns_.cend(), [&](const HostedCampaign &entry)
    {
        return entry.toData().id == selectedId;
    });
    if (campaign == hostedCampaigns_.cend() || id.isEmpty() || QUuid(id).toString(QUuid::WithoutBraces) != id)
    {
        setErrorMessage(tr("La campagna selezionata non è più disponibile."));
        return false;
    }
    const auto selected = campaign->toData();
    if (QString::fromStdString(selected.name) != confirmationName || (selected.code ? normalizedCode(*selected.code) : QString{}) != code)
    {
        setErrorMessage(tr("La conferma non corrisponde alla campagna selezionata."));
        return false;
    }

    const auto root = QDir(campaignDirectory_).canonicalPath();
    const auto path = QDir(root).absoluteFilePath(id);
    const QFileInfo folder(path);
    if (campaignDirectory_.isEmpty() || root.isEmpty() || !folder.isDir() || folder.isSymLink() || folder.canonicalFilePath() != path)
    {
        setErrorMessage(tr("Impossibile accedere alla cartella della campagna."));
        return false;
    }

    const QDir directory(path);
    QLockFile lock(hostedLockPath(directory));
    lock.setStaleLockTime(0);
    if (!lock.tryLock())
    {
        setErrorMessage(tr("La campagna è in uso o non è accessibile. Chiudila nelle altre finestre e riprova."));
        return false;
    }
    const auto manifest = readCampaignData(directory.filePath(QStringLiteral("campaign.json")));
    if (manifest.value(QStringLiteral("name")).toString().trimmed() != confirmationName
        || manifest.value(QStringLiteral("code")).toString().toUpper() != code)
    {
        setErrorMessage(tr("La campagna salvata è cambiata. Riapri l’app prima di riprovare."));
        return false;
    }
    if (!moveToTrash_(path))
    {
        setErrorMessage(tr("Impossibile spostare la campagna nel Cestino."));
        return false;
    }
    hostedCampaigns_.removeAt(campaign - hostedCampaigns_.cbegin());
    emit hostedCampaignsChanged();
    return true;
}

bool SessionController::forgetJoinedCampaign(const QString &id)
{
    clearError();
    if (busy() || !activeName_.isEmpty())
    {
        setErrorMessage(tr("Disconnettiti e chiudi la campagna prima di rimuoverla dalla lista."));
        return false;
    }

    const auto selectedId = id.toStdString();
    const auto campaign = std::find_if(campaigns_.cbegin(), campaigns_.cend(), [&](const JoinedCampaign &entry)
    {
        return entry.toData().id == selectedId;
    });
    if (campaign == campaigns_.cend())
    {
        setErrorMessage(tr("La campagna selezionata non è più disponibile."));
        return false;
    }
    if (!campaignDirectory_.isEmpty())
    {
        const auto path = QDir(campaignDirectory_).absoluteFilePath(id + QStringLiteral(".json"));
        const QFileInfo file(path);
        if (file.isSymLink() || (file.exists() && (!file.isFile()
            || readCampaignData(path).value(QStringLiteral("token")).toString() != QString::fromStdString(campaign->toData().token.value())
            || !QFile::remove(path))))
        {
            setErrorMessage(tr("Impossibile rimuovere la campagna salvata su questo PC."));
            return false;
        }
    }
    campaigns_.removeAt(campaign - campaigns_.cbegin());
    emit campaignsChanged();
    return true;
}

void SessionController::openHostedCampaign(int campaignIndex)
{
    if (busy() || !activeName_.isEmpty() || campaignIndex < 0 || campaignIndex >= hostedCampaigns_.size()) return;
    clearError();
    auto data = hostedCampaigns_.at(campaignIndex).toData();
    try
    {
        const QDir directory(QDir(campaignDirectory_).filePath(QString::fromStdString(data.id)));
        data.code = campaignCode(readCampaignData(directory.filePath(QStringLiteral("campaign.json"))));
    }
    catch (const std::exception &)
    {
        setErrorMessage(tr("Impossibile caricare il codice d’invito della campagna."));
        return;
    }
    openHostedCampaign_ = campaignIndex;
    hostedCampaigns_[campaignIndex] = HostedCampaign(std::move(data));
    const auto view = hostedCampaigns_.at(campaignIndex).toView();
    activeName_ = QString::fromStdString(view.name);
    openInviteCode_ = normalizedCode(*view.code);
    emit hostedCampaignsChanged();
    emit activeNameChanged();
    emit sessionOpened();
}

void SessionController::closeHostedCampaign()
{
    if (!openHostedCampaign_ || hosting_ || busy()) return;
    openHostedCampaign_.reset();
    openInviteCode_.clear();
    activeName_.clear();
    emit activeNameChanged();
    emit sessionClosed();
}

std::optional<std::string> SessionController::validatedDisplayName(const QString &displayName)
{
    try { return normalizeDisplayName(displayName.toStdString()); }
    catch (const std::invalid_argument &)
    {
        setErrorMessage(tr("Inserisci un nome visualizzato da 1 a 48 caratteri, su una sola riga."));
        return std::nullopt;
    }
}

void SessionController::startHosting(int port, const QString &displayName)
{
    if (!openHostedCampaign_ || hosting_ || busy()) return;
    clearError();
    if (port < 0 || port > 65535)
    {
        setErrorMessage(tr("Inserisci una porta valida."));
        return;
    }

    const auto name = validatedDisplayName(displayName);
    if (!name) return;
    try
    {
        hostingReply_ = std::async(std::launch::async, [this, campaign = hostedCampaigns_.at(*openHostedCampaign_).toData(), port, name = *name] {
            const auto finished = qScopeGuard([this] { QMetaObject::invokeMethod(this, &SessionController::finishHosting, Qt::QueuedConnection); });
            return launchHosting(session_, campaignDirectory_, campaign, port, name);
        });
    }
    catch (const std::exception &)
    {
        setErrorMessage(tr("Impossibile avviare l’host."));
        return;
    }
    emit busyChanged();
}

SessionController::Hosting SessionController::launchHosting(SessionClient &client, const QString &campaignDirectory, const HostedCampaignData &campaign, int port, const std::string &displayName)
{
    const QDir directory(QDir(campaignDirectory).filePath(QString::fromStdString(campaign.id)));
    Hosting result;
    result.lock = std::make_unique<QLockFile>(hostedLockPath(directory));
    result.lock->setStaleLockTime(0);
    if (!result.lock->tryLock())
    {
        result.error = result.lock->error() == QLockFile::LockFailedError
            ? tr("Questa campagna è già in hosting su questo PC.")
            : tr("Impossibile accedere alla cartella della campagna.");
        return result;
    }
    try
    {
        const auto manifest = directory.filePath(QStringLiteral("campaign.json"));
        const auto code = campaignCode(readCampaignData(manifest));
        result.session = std::make_unique<SessionServer>(campaign.id, code, directory.filesystemAbsolutePath());
        result.session->setHostDisplayName(displayName);
        result.session->registerSessionInfo(campaign.name);
    }
    catch (const std::exception &)
    {
        result.error = tr("Impossibile preparare il codice, le identità o l’elenco delle schede della campagna.");
    }
    if (result.error.isEmpty())
    {
        try
        {
            result.port = result.session->startHosting("0.0.0.0", static_cast<std::uint16_t>(port));
            client.resumeSession("127.0.0.1", result.port, SessionCode(result.session->getSessionCode()), result.session->issueHostConnectionToken()).get();
        }
        catch (const std::exception &)
        {
            result.error = tr("Impossibile avviare l’host su questa porta. Prova a sceglierne un’altra.");
        }
    }
    if (!result.error.isEmpty())
    {
        client.disconnectFromHost();
        result.session.reset();
        result.lock.reset();
        return result;
    }
    result.endpoints = invitationAddresses(result.port);
    return result;
}

void SessionController::finishHosting()
{
    try
    {
        auto result = hostingReply_.get();
        if (result.error.isEmpty())
        {
            hosting_.emplace(std::move(result));
            const auto client = session_.toView();
            updateManagementPermissions(client.permissions.value_or(PermissionSet{}));
            if (client.participants) updateParticipants(*client.participants, client.userId, true);
            emit hostingChanged();
            handleConnectionUpdate();
        }
        else
        {
            refreshSheetList();
            setErrorMessage(result.error);
        }
    }
    catch (const std::exception &)
    {
        setErrorMessage(tr("Impossibile avviare l’host."));
    }
    emit busyChanged();
}

void SessionController::stopHosting()
{
    if (!hosting_) return;
    permissionsReply_ = {};
    clearError();
    session_.disconnectFromHost();
    refreshAudio();
    refreshSheetList();
    emit currentRoomChanged();
    updateManagementPermissions({});
    roomEditReplies_.clear();
    roomGeometryEditReplies_.clear();
    playerMoves_.clear();
    playerPins_.clear();
    emit playerPinsChanged();
    sheetTreeReplies_.clear();
    mediaReply_ = nullptr;
    sheetRequests_.clear();
    refreshOpenSheets();
    try { hosting_->session->stopHosting(); }
    catch (const std::exception &) { setErrorMessage(tr("Si è verificato un errore durante l’arresto dell’host.")); }
    hosting_.reset();
    setParticipants({});
    emit hostingChanged();
    closeHostedCampaign();
}

void SessionController::enter(const QString &address, const QString &codeText, int campaignIndex, const QString &displayName)
{
    if (busy() || !activeName_.isEmpty()) return;
    clearError();

    const auto parts = address.trimmed().split(u':');
    const auto ip = parts.front().trimmed();
    bool validPort = true;
    const auto port = parts.size() == 2 ? parts.at(1).toUShort(&validPort) : defaultPort;
    if (ip.isEmpty() || parts.size() > 2 || !validPort || port == 0)
    {
        setErrorMessage(tr("Inserisci un indirizzo IPv4 valido. Puoi indicare la porta dopo i due punti."));
        return;
    }

    std::optional<SessionCode> code;
    try { code.emplace(codeText.trimmed().toStdString()); }
    catch (const std::invalid_argument &)
    {
        setErrorMessage(tr("Il codice deve contenere cinque lettere o cifre."));
        return;
    }
    if (campaignIndex < -1 || campaignIndex >= campaigns_.size()) return;

    const auto endpoint = QStringLiteral("%1:%2").arg(ip).arg(port);
    if (campaignIndex == -1)
    {
        for (int index = 0; index < campaigns_.size(); ++index)
        {
            const auto view = campaigns_.at(index).toView();
            if (view.address != endpoint.toStdString() || !view.code.matches(code->value())) continue;
            campaignIndex = index;
            break;
        }
    }

    const auto name = validatedDisplayName(displayName);
    if (!name) return;
    try
    {
        admissionReply_ = campaignIndex == -1
            ? session_.joinSession(ip.toStdString(), port, *code, *name)
            : session_.resumeSession(ip.toStdString(), port, *code, campaigns_.at(campaignIndex).toData().token, *name);
    }
    catch (const std::invalid_argument &)
    {
        setErrorMessage(tr("Inserisci un indirizzo IPv4 valido."));
        return;
    }
    catch (const std::system_error &error)
    {
        setErrorMessage(connectionError(error));
        return;
    }
    catch (const std::exception &)
    {
        setErrorMessage(tr("Impossibile avviare la connessione."));
        return;
    }
    pending_ = Admission{endpoint, *code, campaignIndex, std::nullopt};
    emit busyChanged();
}

void SessionController::disconnectSession()
{
    if (activeName_.isEmpty() || openHostedCampaign_) return;
    permissionsReply_ = {};
    session_.disconnectFromHost();
    refreshAudio();
    refreshSheetList();
    emit currentRoomChanged();
    updateManagementPermissions({});
    roomEditReplies_.clear();
    roomGeometryEditReplies_.clear();
    playerMoves_.clear();
    playerPins_.clear();
    emit playerPinsChanged();
    sheetTreeReplies_.clear();
    mediaReply_ = nullptr;
    sheetRequests_.clear();
    refreshOpenSheets();
    setParticipants({});
    activeName_.clear();
    emit activeNameChanged();
    emit sessionClosed();
}

void SessionController::refreshParticipants()
{
    if (!hosting_ && (pending_ || activeName_.isEmpty() || openHostedCampaign_)) return;
    if (const auto participants = session_.toView<SessionSection::Participants>())
    {
        const auto permissions = session_.toView<SessionSection::Permissions>().value_or(PermissionSet{});
        updateParticipants(*participants, session_.toView<SessionSection::Connection>().userId, permissions.hasAll(Permission::ChangePermissions));
    }
}

void SessionController::handleConnectionUpdate()
{
    if (pending_) { handleReplies(); return; }
    if (!hosting_ && (activeName_.isEmpty() || openHostedCampaign_)) return;
    if (session_.toView<SessionSection::Connection>().state != ClientConnectionState::Disconnected) return;
    if (hosting_) stopHosting();
    else disconnectSession();
    setErrorMessage(tr("La connessione con l’host è stata interrotta."));
}

void SessionController::handleReplies()
{
    using namespace std::chrono_literals;
    if (!pending_)
    {
        pollSheetTreeEdits();
        bool pinsChanged = false;
        std::erase_if(playerMoves_, [&](auto &move) {
            if (move.reply.wait_for(0ms) != std::future_status::ready) return false;
            try {
                move.reply.get();
                if (move.rejoin) playerPins_.removeAll(move.id);
                else if (!playerPins_.contains(move.id)) playerPins_.append(move.id);
                pinsChanged = true;
            } catch (const std::exception &) { setErrorMessage(tr("Il server non ha confermato lo spostamento del giocatore.")); }
            return true;
        });
        if (pinsChanged) {
            emit playerPinsChanged();
        }
        std::erase_if(roomGeometryEditReplies_, [this](auto &move) {
            if (move.reply.wait_for(0ms) != std::future_status::ready) return false;
            try { move.reply.get(); }
            catch (const std::exception &) {
                if (move.annotation) {
                    emit roomAnnotationEditRejected(move.placementId);
                    setErrorMessage(tr("Il server non ha confermato la modifica all’annotazione."));
                } else {
                    emit roomImageEditRejected(move.placementId);
                    setErrorMessage(tr("Il server non ha confermato la modifica all’immagine."));
                }
            }
            return true;
        });
        std::erase_if(roomEditReplies_, [this](auto &reply) {
            if (reply.wait_for(0ms) != std::future_status::ready) return false;
            try { reply.get(); }
            catch (const ProtocolError &error) {
                setErrorMessage(error.code() == ProtocolErrorCode::SheetTokenMissing ? tr("La scheda non ha un’immagine token.") : tr("Il server non ha confermato la modifica alle stanze."));
            }
            catch (const std::exception &) { setErrorMessage(tr("Il server non ha confermato la modifica alle stanze.")); }
            return true;
        });
        pollSheetRequests();
        pollParticipantPermissions();
        return;
    }

    if (admissionReply_.valid())
    {
        if (admissionReply_.wait_for(0ms) != std::future_status::ready) return;
        try { pending_->newToken = admissionReply_.get().userToken; }
        catch (const ProtocolError &error) { failAdmission(rejectionMessage(error.code())); return; }
        catch (const std::system_error &error) { failAdmission(connectionError(error)); return; }
        catch (const std::exception &) { failAdmission(tr("Impossibile completare l’ingresso.")); return; }

        try { infoReply_ = session_.getSessionInfo(); }
        catch (const std::exception &) { finishAdmission({}); }
        return;
    }

    if (infoReply_.wait_for(0ms) != std::future_status::ready) return;
    QString name;
    try
    {
        const auto info = infoReply_.get();
        const auto title = info.find("name");
        if (title != info.end() && title->is_string())
            name = QString::fromStdString(title->get_ref<const std::string &>()).trimmed();
    }
    catch (const std::exception &) {} // A host can omit campaign metadata.
    finishAdmission(name);
}

void SessionController::finishAdmission(const QString &name)
{
    const auto &admission = *pending_;
    auto index = admission.campaignIndex;
    if (index == -1)
    {
        if (!admission.newToken)
        {
            failAdmission(tr("L’host non ha restituito la credenziale per la campagna."));
            return;
        }
        index = static_cast<int>(campaigns_.size());
        campaigns_.append(JoinedCampaign(JoinedCampaignData{
            QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(), admission.address.toStdString(),
            admission.code, tr("Sessione %1").arg(admission.address).toStdString(), *admission.newToken
        }));
    }
    auto &campaign = campaigns_[index];
    campaign.updateConnection(admission.address.toStdString(), admission.code, name.toStdString());
    const bool saved = saveCampaign(campaign.toData());
    const auto client = session_.toView();

    if (client.state != ClientConnectionState::Connected)
    {
        emit campaignsChanged();
        failAdmission(tr("La connessione con l’host è stata interrotta."));
        return;
    }
    activeName_ = QString::fromStdString(campaign.toView().name);
    updateManagementPermissions(client.permissions.value_or(PermissionSet{}));
    pending_.reset();
    if (client.participants)
        updateParticipants(*client.participants, client.userId, client.permissions.value_or(PermissionSet{}).hasAll(Permission::ChangePermissions));
    if (!saved) setErrorMessage(tr("Impossibile salvare la campagna su questo PC."));
    emit campaignsChanged();
    emit activeNameChanged();
    emit busyChanged();
    emit sessionOpened();
}

void SessionController::failAdmission(const QString &message)
{
    session_.disconnectFromHost();
    refreshAudio();
    refreshSheetList();
    emit currentRoomChanged();
    pending_.reset();
    setErrorMessage(message);
    emit busyChanged();
}

void SessionController::setErrorMessage(const QString &message)
{
    if (errorMessage_ == message) return;
    errorMessage_ = message;
    emit errorMessageChanged();
}

void SessionController::updateParticipants(const ParticipantsSnapshot &snapshot, const std::optional<UserId> &localUser, bool canManagePermissions)
{
    QVariantList rows;
    for (const auto &participant : snapshot.participants)
    {
        const bool isSelf = localUser == participant.userId;
        rows.append(QVariantMap{
            {QStringLiteral("userId"), QString::fromStdString(participant.userId)},
            {QStringLiteral("displayName"), QString::fromStdString(participant.displayName)},
            {QStringLiteral("isHost"), participant.isHost},
            {QStringLiteral("isSelf"), isSelf},
            {QStringLiteral("canEditPermissions"), canManagePermissions && !isSelf && !participant.isHost}
        });
    }
    setParticipants(std::move(rows));
}

void SessionController::setParticipants(QVariantList participants)
{
    if (participants_ == participants) return;
    participants_ = std::move(participants);
    emit participantsChanged();
}

void SessionController::readParticipantPermissions(const QString &userId)
{
    requestParticipantPermissions([&] { return session_.getPermissions(userId.toStdString()); }, false);
}

void SessionController::updateParticipantPermissions(const QString &userId, int grant, int revoke)
{
    requestParticipantPermissions([&] { return session_.updatePermissions(userId.toStdString(), PermissionSet::fromMask(grant), PermissionSet::fromMask(revoke)); }, true);
}

void SessionController::cancelParticipantPermissionRead()
{
    if (!savingPermissions_) permissionsReply_ = {};
}

void SessionController::requestParticipantPermissions(const std::function<std::future<nlohmann::json>()> &request, bool saving)
{
    if (permissionsReply_.valid()) return;
    if (!hosting_ && (activeName_.isEmpty() || openHostedCampaign_))
    {
        emit participantPermissionsFailed(tr("La sessione non è attiva."));
        return;
    }
    try
    {
        permissionsReply_ = request();
        savingPermissions_ = saving;
    }
    catch (const std::exception &)
    {
        emit participantPermissionsFailed(tr("Impossibile inviare la richiesta all’host."));
    }
}

void SessionController::pollParticipantPermissions()
{
    using namespace std::chrono_literals;
    if (!permissionsReply_.valid() || permissionsReply_.wait_for(0ms) != std::future_status::ready) return;
    const bool saving = std::exchange(savingPermissions_, false);
    try
    {
        const auto response = permissionsReply_.get();
        const auto &value = response.at("permissions");
        if (!value.is_number_integer()) throw std::invalid_argument("invalid permission response");
        const auto mask = PermissionSet::fromMask(value.get<std::uint64_t>()).toMask();
        if (saving) emit participantPermissionsSaved();
        else emit participantPermissionsLoaded(static_cast<int>(mask));
        return;
    }
    catch (const ProtocolError &error)
    {
        if (error.code() == ProtocolErrorCode::Forbidden)
        {
            emit participantPermissionsFailed(tr("Non hai accesso alla gestione dei permessi di questa persona."));
            return;
        }
        if (saving && error.code() == ProtocolErrorCode::UnknownCommand)
        {
            emit participantPermissionsFailed(tr("L’app dell’host deve essere aggiornata per salvare i permessi."));
            return;
        }
    }
    catch (const std::exception &) {}
    emit participantPermissionsFailed(saving ? tr("Impossibile salvare i permessi.") : tr("Impossibile leggere i permessi."));
}

void SessionController::loadCampaigns()
{
    if (campaignDirectory_.isEmpty()) return;
    const QDir directory(campaignDirectory_);
    for (const auto &entry : directory.entryInfoList({QStringLiteral("*.json")}, QDir::Files | QDir::NoSymLinks, QDir::Name))
    {
        const auto data = readCampaignData(entry.filePath());
        const auto address = data.value(QStringLiteral("address")).toString();
        const auto name = data.value(QStringLiteral("name")).toString();
        if (address.isEmpty() || name.isEmpty()) continue;
        try
        {
            const SessionCode code(data.value(QStringLiteral("code")).toString().toStdString());
            const UserToken token(data.value(QStringLiteral("token")).toString().toStdString());
            campaigns_.append(JoinedCampaign(JoinedCampaignData{
                entry.completeBaseName().toStdString(), address.toStdString(), code, name.toStdString(), token
            }));
        }
        catch (const std::invalid_argument &) {} // Keep unreadable entries on disk.
    }

    for (const auto &entry : directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name))
    {
        const auto id = entry.fileName();
        if (QUuid(id).toString(QUuid::WithoutBraces) != id) continue;
        const auto data = readCampaignData(QDir(entry.filePath()).filePath(QStringLiteral("campaign.json")));
        const auto name = data.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) continue;
        try
        {
            const auto code = campaignCode(data);
            hostedCampaigns_.append(HostedCampaign(HostedCampaignData{id.toStdString(), name.toStdString(), code}));
        }
        catch (const std::invalid_argument &) {} // Keep unreadable entries on disk.
    }
}

bool SessionController::saveCampaign(const JoinedCampaignData &campaign) const
{
    if (campaignDirectory_.isEmpty() || !QDir().mkpath(campaignDirectory_)) return false;
    const QJsonObject data{
        {QStringLiteral("address"), QString::fromStdString(campaign.address)},
        {QStringLiteral("code"), normalizedCode(campaign.code)},
        {QStringLiteral("name"), QString::fromStdString(campaign.name)},
        {QStringLiteral("token"), QString::fromStdString(campaign.token.value())}
    };
    return writeCampaignData(QDir(campaignDirectory_).filePath(QString::fromStdString(campaign.id) + QStringLiteral(".json")), data);
}
