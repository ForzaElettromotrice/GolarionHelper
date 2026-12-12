#include "profile_controller.hpp"

#include <QCoreApplication>
#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QSettings>
#include <QUuid>

namespace {
const QString personal = QStringLiteral("personal");
QSettings profileSettings(const QString &file)
{
    if (file.isEmpty()) return QSettings{};
    return QSettings(file, QSettings::IniFormat);
}

}

struct ProfileController::Instance {
    explicit Instance(const QString &path) : lock(path) { lock.setStaleLockTime(0); }
    QLockFile lock;
    QLocalServer server;
};

ProfileController::ProfileController(QString root, std::function<bool(const QString &)> moveToTrash)
    : root_(std::move(root)), registry_(QDir(root_).filePath("profiles/index.ini")),
      moveToTrash_(moveToTrash ? std::move(moveToTrash) : [](const QString &path) { return QFile::moveToTrash(path); }) {}
ProfileController::~ProfileController() = default;

QString ProfileController::label(const QString &id) const
{
    if (id == personal) return tr("Personale");
    if (QUuid(id).isNull() || QUuid(id).toString(QUuid::WithoutBraces) != id) return {};
    return QSettings(registry_, QSettings::IniFormat).value("names/" + id).toString();
}

QString ProfileController::defaultId() const
{
    const auto id = QSettings(registry_, QSettings::IniFormat).value("default").toString();
    return label(id).isEmpty() ? personal : id;
}

QString ProfileController::name() const { return label(id_); }
QStringList ProfileController::recentInkColors() const
{
    return profileSettings(settingsFile()).value("Room/recentInkColors").toStringList();
}
void ProfileController::rememberInkColor(const QString &value)
{
    const QColor color(value);
    if (!color.isValid()) return;
    auto colors = recentInkColors();
    colors.removeAll(color.name());
    colors.prepend(color.name());
    profileSettings(settingsFile()).setValue("Room/recentInkColors", colors.mid(0,5));
    Q_EMIT recentInkColorsChanged();
}
QString ProfileController::directory() const { return QDir(root_).filePath("profiles/" + id_); }
QString ProfileController::settingsFile() const { return id_ == personal ? QString{} : QDir(directory()).filePath("settings.ini"); }
QString ProfileController::displayName() const
{
    auto settings = profileSettings(settingsFile());
    return settings.value("Profile/displayName", id_ == personal ? QStringLiteral("Franco") : name()).toString();
}
void ProfileController::setDisplayName(const QString &value)
{
    if (value.trimmed().isEmpty() || value == displayName()) return;
    auto settings = profileSettings(settingsFile());
    settings.setValue("Profile/displayName", value.trimmed());
    settings.sync();
    Q_EMIT displayNameChanged();
}

QVariantList ProfileController::profiles() const
{
    QSettings index(registry_, QSettings::IniFormat);
    index.beginGroup("names");
    auto ids = index.childKeys();
    ids.sort();
    ids.prepend(personal);
    QVariantList rows;
    const auto preferred = defaultId();
    for (const auto &id : ids)
        if (const auto text = label(id); !text.isEmpty())
            rows.append(QVariantMap{{"id", id}, {"name", text}, {"current", id == id_}, {"preferred", id == preferred}, {"canDelete", id != personal && id != id_}});
    return rows;
}

QString ProfileController::createProfile(const QString &value)
{
    const auto text = value.trimmed();
    if (text.isEmpty() || text.size() > 48) { Q_EMIT error(tr("Inserisci un nome da 1 a 48 caratteri.")); return {}; }
    for (const auto &row : profiles())
        if (!row.toMap().value("name").toString().compare(text, Qt::CaseInsensitive)) { Q_EMIT error(tr("Esiste già un profilo con questo nome.")); return {}; }
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSettings index(registry_, QSettings::IniFormat);
    index.setValue("names/" + id, text);
    index.sync();
    if (index.status() != QSettings::NoError) { Q_EMIT error(tr("Impossibile salvare il profilo.")); return {}; }
    return id;
}
bool ProfileController::deleteProfile(const QString &id)
{
    if (id == personal || id == id_) { Q_EMIT error(tr("Non puoi eliminare Personale o il profilo in uso.")); return false; }
    QLockFile operation(registry_ + ".operation");
    if (!operation.tryLock(500)) { Q_EMIT error(tr("Elenco dei profili occupato. Riprova.")); return false; }
    const auto name = label(id);
    if (name.isEmpty()) { Q_EMIT error(tr("Profilo sconosciuto.")); return false; }
    const QFileInfo folder(QDir(root_).filePath("profiles/" + id));
    if (folder.isSymLink() || (folder.exists() && !folder.isDir())) { Q_EMIT error(tr("Cartella del profilo non valida.")); return false; }
    if (folder.exists()) {
        QLockFile active(QDir(folder.absoluteFilePath()).filePath("instance.lock"));
        active.setStaleLockTime(0);
        if (!active.tryLock()) { Q_EMIT error(tr("Chiudi la finestra del profilo prima di eliminarlo.")); return false; }
    }
    // The operation lock prevents another window from opening the profile while its folder is moved.
    QSettings index(registry_, QSettings::IniFormat);
    const bool preferred = index.value("default").toString() == id;
    index.remove("names/" + id);
    if (preferred) index.remove("default");
    index.sync();
    if (index.status() != QSettings::NoError) { Q_EMIT error(tr("Impossibile aggiornare l’elenco dei profili.")); return false; }
    if (folder.exists() && !moveToTrash_(folder.absoluteFilePath())) {
        index.setValue("names/" + id, name);
        if (preferred) index.setValue("default", id);
        index.sync();
        Q_EMIT error(tr("Impossibile spostare il profilo nel cestino."));
        return false;
    }
    return true;
}

void ProfileController::setDefault(const QString &id)
{
    QLockFile operation(registry_ + ".operation");
    if (!operation.tryLock(500)) { Q_EMIT error(tr("Elenco dei profili occupato. Riprova.")); return; }
    if (label(id).isEmpty()) return;
    QSettings index(registry_, QSettings::IniFormat);
    index.setValue("default", id);
    index.sync();
    if (index.status() != QSettings::NoError) Q_EMIT error(tr("Impossibile salvare il profilo predefinito."));
}

ProfileController::OpenResult ProfileController::select(const QString &id)
{
    if (root_.isEmpty() || !QDir().mkpath(QDir(root_).filePath("profiles"))) { Q_EMIT error(tr("Cartella dei profili non disponibile.")); return OpenResult::Failed; }
    QLockFile operation(registry_ + ".operation");
    if (!operation.tryLock(500)) { Q_EMIT error(tr("Elenco dei profili occupato. Riprova.")); return OpenResult::Failed; }
    if (label(id).isEmpty()) { Q_EMIT error(tr("Profilo sconosciuto.")); return OpenResult::Failed; }
    if (id == id_) return OpenResult::AlreadyOpen;
    const auto path = QDir(root_).filePath("profiles/" + id);
    if (root_.isEmpty() || !QDir().mkpath(path)) { Q_EMIT error(tr("Cartella dei profili non disponibile.")); return OpenResult::Failed; }
    const auto key = "golarion-" + QCryptographicHash::hash(QDir(path).canonicalPath().toUtf8(), QCryptographicHash::Sha256).toHex().left(32);
    auto next = std::make_unique<Instance>(QDir(path).filePath("instance.lock"));
    if (!next->lock.tryLock()) {
        if (next->lock.error() != QLockFile::LockFailedError) { Q_EMIT error(tr("Impossibile bloccare il profilo.")); return OpenResult::Failed; }
        QLocalSocket peer;
        peer.connectToServer(key);
        peer.waitForConnected(250);
        return OpenResult::AlreadyOpen;
    }
    operation.unlock();
    if (instance_ && canLeave && !canLeave()) return OpenResult::Failed;
    QLocalServer::removeServer(key);
    next->server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!next->server.listen(key)) { Q_EMIT error(tr("Impossibile attivare la finestra del profilo.")); return OpenResult::Failed; }
    connect(&next->server, &QLocalServer::newConnection, this, [this, server = &next->server] {
        while (auto *peer = server->nextPendingConnection()) peer->deleteLater();
        Q_EMIT activationRequested();
    });
    Q_EMIT switching();
    auto previous = std::move(instance_);
    instance_ = std::move(next);
    id_ = id;
    Q_EMIT profileChanged();
    Q_EMIT recentInkColorsChanged();
    Q_EMIT displayNameChanged();
    return OpenResult::Opened;
}

void ProfileController::openProfile(const QString &id, bool separate)
{
    if (label(id).isEmpty()) return;
    if (!separate) { select(id); return; }
    if (id == id_) { Q_EMIT activationRequested(); return; }
    if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--profile", id}))
        Q_EMIT error(tr("Impossibile aprire una nuova finestra."));
}
