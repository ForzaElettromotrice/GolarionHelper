#pragma once

#include "golarion/play/client_protocol.hpp"
#include "golarion/play/resource_manager.hpp"
#include "golarion/play/library_create_kind.hpp"

#include <cstdint>
#include <functional>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace golarion::play
{
    enum class SessionSection { Library, Connection, Permissions, Participants, OpenSheets, Rooms, Audio };

    class SessionClient final
    {
    public:
        using SubscriptionId = std::uint64_t;
        using Subscriber = std::function<void(SessionEvent)>;

        SessionClient();
        [[nodiscard]] SubscriptionId subscribe(Subscriber callback);
        bool unsubscribe(SubscriptionId id);

        std::future<ClientAdmission> joinSession(std::string ip, std::uint16_t port, SessionCode code, std::string displayName = "Giocatore");
        std::future<ClientAdmission> resumeSession(std::string ip, std::uint16_t port, SessionCode code, UserToken token, std::optional<std::string> displayName = std::nullopt);
        void disconnectFromHost();
        ClientSnapshot getClientState() const;
        ClientSnapshot toView() const;
        template<SessionSection Section>
        auto toView() const;

        std::future<nlohmann::json> importImage(std::filesystem::path file, std::optional<std::string> folder = std::nullopt);
        std::future<nlohmann::json> importAudio(std::filesystem::path file, std::optional<std::string> folder = std::nullopt);
        std::future<nlohmann::json> openSheet(std::string id);
        std::future<nlohmann::json> updateSheet(std::string id, nlohmann::json changes);
        std::future<nlohmann::json> closeSheet(std::string id);
        std::future<nlohmann::json> createLibraryEntry(LibraryCreateKind kind, std::string name, std::optional<std::string> parent = std::nullopt);
        std::future<nlohmann::json> deleteLibraryEntry(std::string id);
        std::future<nlohmann::json> duplicateLibrarySheet(std::string id);
        std::future<nlohmann::json> moveLibraryEntry(std::string id, std::optional<std::string> folder);
        std::future<nlohmann::json> setLibraryAccess(std::string id, UserId user, std::optional<LibraryAccess> access);
        std::future<nlohmann::json> createRoom(std::string room);
        std::future<nlohmann::json> createRoom(std::string room, int width, int height);
        std::future<nlohmann::json> deleteRoom(std::string room);
        std::future<nlohmann::json> insertAudio(std::string asset, AudioInsert mode, std::string target = {});
        std::future<nlohmann::json> controlAudio(std::string id, PlaybackAction action, std::int64_t duration = 0, std::int64_t position = 0, bool loop = false, std::string target = {});
        std::future<nlohmann::json> moveUserToRoom(UserId user, std::string room);
        std::future<nlohmann::json> expandRoom(std::string room, RoomSide side, int count);
        std::future<nlohmann::json> addRoomAnnotation(std::string room, RoomAnnotation annotation);
        std::future<nlohmann::json> transformRoomText(std::string room, std::string id, RoomPoint anchor, double size);
        std::future<nlohmann::json> transformRoomStroke(std::string room, std::string id, RoomPoint anchor, double width);
        std::future<nlohmann::json> placeRoomImage(std::string room, std::string id, double x, double y, double width, double height, RoomLayer layer = RoomLayer::Map);
        std::future<nlohmann::json> setRoomImageLayer(std::string room, std::string placementId, RoomLayer layer);
        std::future<nlohmann::json> updateToken(std::string room, std::string placementId, TokenAction action, nlohmann::json value);
        std::future<nlohmann::json> moveRoomImage(std::string room, std::string placementId, double x, double y);
        std::future<nlohmann::json> resizeRoomImage(std::string room, std::string placementId, double width, double height);
        std::future<nlohmann::json> rotateRoomImage(std::string room, std::string placementId, double angle);
        std::future<nlohmann::json> reorderRoomImage(std::string room, std::string placementId, LayerStep step);
        std::future<nlohmann::json> flipRoomImage(std::string room, std::string placementId);
        std::future<nlohmann::json> deleteRoomImage(std::string room, std::string placementId);
        std::future<nlohmann::json> getPermissions(std::optional<UserId> user = std::nullopt);
        std::future<nlohmann::json> updatePermissions(UserId user, PermissionSet grant, PermissionSet revoke);
        std::future<nlohmann::json> applyPermissionPreset(UserId user, PermissionPreset preset);
        std::future<nlohmann::json> getSessionInfo();
        std::future<nlohmann::json> getParticipants();
        void on_event(std::string_view name, ClientProtocol::EventCallback callback);

    private:
        void notifySubscribers(SessionEvent event);
        std::mutex subscriptionsMutex_;
        std::map<SubscriptionId, std::shared_ptr<const Subscriber>> subscriptions_;
        SubscriptionId nextSubscriptionId_ = 1;
        ResourceManager resourceManager_;
        ClientProtocol protocolManager_;
    };

    template<>
    inline auto SessionClient::toView<SessionSection::Audio>() const { return protocolManager_.audioView(); }
    template<>
    inline auto SessionClient::toView<SessionSection::Rooms>() const
    {
        return protocolManager_.roomListView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Library>() const
    {
        return protocolManager_.libraryListView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::OpenSheets>() const
    {
        return protocolManager_.openSheetsView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Connection>() const
    {
        return protocolManager_.connectionView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Permissions>() const
    {
        return protocolManager_.permissionsView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Participants>() const
    {
        return protocolManager_.participantsView();
    }
}
