#pragma once

#include "golarion/play/client_protocol.hpp"
#include "golarion/play/resource_manager.hpp"

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace golarion::play
{
    enum class SessionSection { Sheets, Connection, Permissions, Participants, OpenSheets, Rooms };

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

        std::future<nlohmann::json> openSheet(std::string id);
        std::future<nlohmann::json> updateSheet(std::string id, nlohmann::json changes);
        std::future<nlohmann::json> closeSheet(std::string id);
        std::future<nlohmann::json> createSheet(std::string name, std::optional<std::string> parent = std::nullopt);
        std::future<nlohmann::json> createFolder(std::string name, std::optional<std::string> parent = std::nullopt);
        std::future<nlohmann::json> deleteSheet(std::string id);
        std::future<nlohmann::json> deleteFolder(std::string id);
        std::future<nlohmann::json> moveSheetEntry(std::string id, std::optional<std::string> folder);
        std::future<nlohmann::json> setSheetAccess(std::string id, UserId user, std::optional<SessionSheetAccess> access);
        std::future<nlohmann::json> createRoom(std::string room);
        std::future<nlohmann::json> createRoom(std::string room, int width, int height);
        std::future<nlohmann::json> deleteRoom(std::string room);
        std::future<nlohmann::json> moveUserToRoom(UserId user, std::string room);
        std::future<nlohmann::json> expandRoom(std::string room, RoomSide side, int count);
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
    inline auto SessionClient::toView<SessionSection::Rooms>() const
    {
        return protocolManager_.roomListView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Sheets>() const
    {
        return protocolManager_.sheetListView();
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
