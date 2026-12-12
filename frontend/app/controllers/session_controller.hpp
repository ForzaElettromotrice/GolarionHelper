#pragma once

#include "golarion/play/session_client.hpp"
#include "golarion/play/session_server.hpp"
#include "golarion/play/campaign.hpp"
#include "sheet_controller.hpp"
#include "room_audio_output.hpp"

#include <QLockFile>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QFutureWatcher>
#include <QString>
#include <QStringList>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <future>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class SessionController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the application")
    Q_PROPERTY(QVariantList campaigns READ campaigns NOTIFY campaignsChanged FINAL)
    Q_PROPERTY(QVariantList hostedCampaigns READ hostedCampaigns NOTIFY hostedCampaignsChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
    Q_PROPERTY(QString activeName READ activeName NOTIFY activeNameChanged FINAL)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged FINAL)
    Q_PROPERTY(bool hostedCampaignOpen READ hostedCampaignOpen NOTIFY activeNameChanged FINAL)
    Q_PROPERTY(int hostingPort READ hostingPort NOTIFY hostingChanged FINAL)
    Q_PROPERTY(QStringList inviteEndpoints READ inviteEndpoints NOTIFY hostingChanged FINAL)
    Q_PROPERTY(QString inviteCode READ inviteCode NOTIFY activeNameChanged FINAL)
    Q_PROPERTY(QVariantList participants READ participants NOTIFY participantsChanged FINAL)
    Q_PROPERTY(QVariantMap sheetList READ sheetList NOTIFY sheetListChanged FINAL)
    Q_PROPERTY(QVariantMap currentRoom READ currentRoom NOTIFY currentRoomChanged FINAL)
    Q_PROPERTY(QVariantMap tokenSheets READ tokenSheets NOTIFY tokenSheetsChanged FINAL)
    Q_PROPERTY(QStringList audioTrackIds READ audioTrackIds NOTIFY audioTrackIdsChanged FINAL)
    Q_PROPERTY(QVariantMap audioStates READ audioStates NOTIFY audioChanged FINAL)
    Q_PROPERTY(QVariantMap capabilities READ capabilities NOTIFY capabilitiesChanged FINAL)
    Q_PROPERTY(bool canManageAudio READ canManageAudio NOTIFY canManageAudioChanged FINAL)
    Q_PROPERTY(QVariantList visibleRooms READ visibleRooms NOTIFY currentRoomChanged FINAL)
    Q_PROPERTY(bool canManageRooms READ canManageRooms NOTIFY canManageRoomsChanged FINAL)
    Q_PROPERTY(bool canImportImages READ canImportImages NOTIFY canImportImagesChanged FINAL)
    Q_PROPERTY(bool canManageSheets READ canManageSheets NOTIFY canManageSheetsChanged FINAL)

public:
    enum class LibraryAccessChoice { ReadOnly, ReadWrite, Revoke };
    Q_ENUM(LibraryAccessChoice)

    explicit SessionController(QString campaignDirectory, std::function<bool(const QString &)> moveToTrash = {});
    ~SessionController() override;

    QVariantList campaigns() const;
    QVariantList hostedCampaigns() const;
    bool busy() const;
    QString activeName() const;
    QString errorMessage() const;
    bool hostedCampaignOpen() const;
    int hostingPort() const;
    QStringList inviteEndpoints() const;
    QString inviteCode() const;
    QVariantList participants() const;
    QVariantMap sheetList() const;
    QVariantMap currentRoom() const;
    QStringList audioTrackIds() const { return audioIds_; }
    QVariantMap audioStates() const { return audioStates_; }
    QVariantMap capabilities() const;
    Q_INVOKABLE int presetMask(const QString &preset) const;
    bool canManageAudio() const { return canManageAudio_; }
    enum class AudioCommand { Play, Pause, Stop, Seek, Loop, Remove, ReplaceTarget };
    enum class InsertMode { Solo, Add, Replace };
    Q_ENUM(InsertMode)
    Q_ENUM(AudioCommand)
    Q_INVOKABLE void controlAudio(const QString &id, AudioCommand command, qint64 value = 0, const QString &target = {});
    QVariantList visibleRooms() const;
    Q_PROPERTY(QVariantMap userRooms READ userRooms NOTIFY currentRoomChanged FINAL)
    QVariantMap userRooms() const;
    bool canManageRooms() const { return canManageRooms_; }
    Q_INVOKABLE int keyboardModifiers() const;
    Q_INVOKABLE void expandRoom(const QString &room, const QString &side, int count);
    Q_INVOKABLE void placeRoomImage(const QString &id, double x, double y, double width, double height, int layer = 0);
    Q_INVOKABLE void setRoomImageLayer(const QString &placementId, int layer);
    Q_INVOKABLE void addRoomAnnotation(bool isText, int layer, const QString &color, const QVariantList &points, const QString &text);
    Q_INVOKABLE void transformRoomAnnotation(bool isText, const QString &id, double x, double y, double size);
    enum class TokenEdit { Name, ShowName, ShowHealth, Linked, Heal, Damage, NonLethal };
    Q_ENUM(TokenEdit)
    Q_INVOKABLE void updateToken(const QString &placementId, TokenEdit action, const QVariant &value);
    Q_INVOKABLE void moveRoomImage(const QString &placementId, double x, double y);
    Q_INVOKABLE void resizeRoomImage(const QString &placementId, double width, double height);
    Q_INVOKABLE void rotateRoomImage(const QString &placementId, double angle);
    Q_INVOKABLE void reorderRoomImage(const QString &placementId, bool forward);
    Q_INVOKABLE void flipRoomImage(const QString &placementId);
    Q_INVOKABLE void deleteRoomImage(const QString &placementId);
    Q_INVOKABLE void createRoom(const QString &name, int columns, int rows);
    Q_INVOKABLE void deleteRoom(const QString &name);
    Q_INVOKABLE void insertAudio(const QString &asset, InsertMode mode, const QString &target = {});
    Q_INVOKABLE void movePartyToRoom(const QString &room);
    Q_INVOKABLE void moveSelfToRoom(const QString &room);
    Q_INVOKABLE void movePlayerToRoom(const QString &userId, const QString &room, bool rejoinParty);
    Q_PROPERTY(QStringList playerPins READ playerPins NOTIFY playerPinsChanged FINAL)
    QStringList playerPins() const { return playerPins_; }
    bool canImportImages() const { return canImportImages_; }
    bool canManageSheets() const { return canManageSheets_; }
    Q_INVOKABLE void importSessionImage(const QUrl &file, const QString &folderId);
    Q_INVOKABLE void importSessionAudio(const QUrl &file, const QString &folderId);
    Q_INVOKABLE void createSessionSheet(const QString &name, const QString &folderId);
    Q_INVOKABLE void duplicateSessionSheet(const QString &id);
    Q_INVOKABLE void openSessionSheet(const QString &id);
    QVariantMap tokenSheets() const;
    Q_INVOKABLE void closeSessionSheet(const QString &id);
    Q_INVOKABLE void createSessionFolder(const QString &name, const QString &parentId);
    Q_INVOKABLE void moveSessionEntry(const QString &id, const QString &folderId);
    Q_INVOKABLE void deleteSessionEntry(const QString &id);
    Q_INVOKABLE void setSessionLibraryAccess(const QString &id, const QString &userId, LibraryAccessChoice access);

    Q_INVOKABLE void enter(const QString &address, const QString &code, int campaignIndex, const QString &displayName);
    Q_INVOKABLE void disconnectSession();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE bool createHostedCampaign(const QString &name);
    Q_INVOKABLE bool copyHostedCampaignName(const QString &id);
    Q_INVOKABLE bool trashHostedCampaign(const QString &id, const QString &confirmationName, const QString &code);
    Q_INVOKABLE bool forgetJoinedCampaign(const QString &id);
    Q_INVOKABLE void openHostedCampaign(int campaignIndex);
    Q_INVOKABLE void closeHostedCampaign();
    Q_INVOKABLE void startHosting(int port, const QString &displayName);
    Q_INVOKABLE void stopHosting();
    Q_INVOKABLE void copyInvitationText(const QString &text);
    Q_INVOKABLE void readParticipantPermissions(const QString &userId);
    Q_INVOKABLE void updateParticipantPermissions(const QString &userId, int grant, int revoke);
    Q_INVOKABLE void cancelParticipantPermissionRead();

signals:
    void sessionSheetReady(QString id, SheetController *presenter);
    void sessionSheetRemoved(QString id);
    void campaignsChanged();
    void hostedCampaignsChanged();
    void busyChanged();
    void activeNameChanged();
    void hostingChanged();
    void participantsChanged();
    void playerPinsChanged();
    void sheetListChanged();
    void currentRoomChanged();
    void tokenSheetsChanged();
    void audioTrackIdsChanged();
    void audioChanged();
    void capabilitiesChanged();
    void canManageAudioChanged();
    void roomImageEditRejected(const QString &placementId);
    void roomAnnotationEditRejected(const QString &id);
    void canManageRoomsChanged();
    void canImportImagesChanged();
    void canManageSheetsChanged();
    void errorMessageChanged();
    void sessionOpened();
    void sessionClosed();
    void participantPermissionsLoaded(int mask);
    void participantPermissionsSaved();
    void participantPermissionsFailed(const QString &message);

private:
    struct Admission
    {
        QString address;
        golarion::play::SessionCode code;
        int campaignIndex;
        std::optional<golarion::play::UserToken> newToken;
    };

    struct Hosting
    {
        // Shut down the session before releasing the archive lock.
        std::unique_ptr<QLockFile> lock;
        std::unique_ptr<golarion::play::SessionServer> session;
        QStringList endpoints;
        QString error;
        int port = 0;
    };

    static Hosting launchHosting(golarion::play::SessionClient &client, const QString &campaignDirectory, const golarion::play::HostedCampaignData &campaign, int port, const std::string &displayName);
    std::optional<std::string> validatedDisplayName(const QString &displayName);
    void finishHosting();
    void loadCampaigns();
    bool saveCampaign(const golarion::play::JoinedCampaignData &data) const;
    void handleConnectionUpdate();
    void handleReplies();
    void refreshParticipants();
    void refreshSheetList();
    void refreshOpenSheets();
    void refreshTokenSubscriptions();
    void requestSheet(const QString &id, bool open);
    QSet<QString> tokenIds_, windowIds_;
    void pollSheetRequests();
    void updateManagementPermissions(golarion::play::PermissionSet permissions);
    void requestSheetCreation(const QString &name, const QString &parentId, bool folder);
    void submitSheetTreeCommand(const std::function<std::future<nlohmann::json>()> &request);
    void pollSheetTreeEdits();
    void finishAdmission(const QString &name);
    void failAdmission(const QString &message);
    void setErrorMessage(const QString &message);
    void updateParticipants(const golarion::play::ParticipantsSnapshot &snapshot, const std::optional<golarion::play::UserId> &localUser, bool canManagePermissions);
    void setParticipants(QVariantList participants);
    void requestParticipantPermissions(const std::function<std::future<nlohmann::json>()> &request, bool saving);
    void pollParticipantPermissions();

    const QString campaignDirectory_;
    const std::function<bool(const QString &)> moveToTrash_;
    QList<golarion::play::JoinedCampaign> campaigns_;
    QList<golarion::play::HostedCampaign> hostedCampaigns_;
    QString activeName_;
    QString errorMessage_;
    QVariantList participants_;
    std::optional<Admission> pending_;
    std::future<golarion::play::ClientAdmission> admissionReply_;
    std::future<nlohmann::json> infoReply_;
    std::future<nlohmann::json> permissionsReply_;
    bool savingPermissions_ = false;
    golarion::play::SessionClient session_;
    void refreshAudio();
    std::map<QString,std::unique_ptr<RoomAudioOutput>> outputs_;
    QStringList audioIds_;
    QVariantMap audioStates_;
    QString observedRoom_;
    golarion::play::PermissionSet permissions_;
    bool canManageAudio_ = false;
    golarion::play::SessionClient::SubscriptionId subscription_;
    std::shared_ptr<const golarion::play::SessionLibraryList> sheetList_;
    bool canImportImages_ = false;
    bool canManageSheets_ = false;
    bool canManageRooms_ = false;
    std::vector<std::future<nlohmann::json>> roomEditReplies_;
    struct RoomGeometryEditReply { QString placementId; std::future<nlohmann::json> reply; bool annotation = false; };
    std::vector<RoomGeometryEditReply> roomGeometryEditReplies_;
    QStringList playerPins_;
    struct PlayerMove { QString id; bool rejoin; std::future<nlohmann::json> reply; };
    std::vector<PlayerMove> playerMoves_;
    void importSessionMedia(const QUrl &file, const QString &folderId, bool audio);
    QFutureWatcher<bool> *mediaReply_ = nullptr; // Owned by this controller.
    std::vector<std::future<nlohmann::json>> sheetTreeReplies_;
    std::map<QString, SheetController *> sheetPresenters_;
    enum class SheetOperation { Open, Close, Edit };
    struct SheetRequest { QString id; SheetOperation operation; std::future<nlohmann::json> reply; nlohmann::json fallback = nullptr; QPointer<SheetController> sender{}; };
    std::vector<SheetRequest> sheetRequests_;
    std::optional<int> openHostedCampaign_;
    QString openInviteCode_;
    std::optional<Hosting> hosting_;
    std::future<Hosting> hostingReply_;
};
