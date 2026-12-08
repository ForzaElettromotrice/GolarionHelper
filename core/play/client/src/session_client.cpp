#include "golarion/play/session_client.hpp"

#include "golarion/play/client_permission_manager.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace golarion::play
{
    SessionClient::SessionClient() : protocolManager_(resourceManager_, [this](SessionEvent event) { notifySubscribers(event); }) {}

    SessionClient::SubscriptionId SessionClient::subscribe(Subscriber callback)
    {
        if (!callback) throw std::invalid_argument("subscription callback is empty");
        const std::lock_guard lock(subscriptionsMutex_);
        if (nextSubscriptionId_ == 0) throw std::overflow_error("subscription IDs exhausted");
        const auto id = nextSubscriptionId_++;
        subscriptions_.emplace(id, std::make_shared<const Subscriber>(std::move(callback)));
        return id;
    }

    bool SessionClient::unsubscribe(SubscriptionId id)
    {
        decltype(subscriptions_)::node_type removed;
        {
            const std::lock_guard lock(subscriptionsMutex_);
            removed = subscriptions_.extract(id);
        }
        return !removed.empty();
    }

    void SessionClient::notifySubscribers(SessionEvent event)
    {
        std::vector<std::shared_ptr<const Subscriber>> subscribers;
        {
            const std::lock_guard lock(subscriptionsMutex_);
            subscribers.reserve(subscriptions_.size());
            for (const auto &[id, callback] : subscriptions_) subscribers.push_back(callback);
        }
        for (const auto &callback : subscribers)
        {
            try { (*callback)(event); }
            catch (...) { /* An observer must not interrupt delivery or disconnect the client. */ }
        }
    }

    std::future<ClientAdmission> SessionClient::joinSession(std::string ip, std::uint16_t port, SessionCode code, std::string displayName)
    {
        return protocolManager_.joinSession(std::move(ip), port, std::move(code), std::move(displayName));
    }

    std::future<ClientAdmission> SessionClient::resumeSession(std::string ip, std::uint16_t port, SessionCode code, UserToken token, std::optional<std::string> displayName)
    {
        return protocolManager_.resumeSession(std::move(ip), port, std::move(code), std::move(token), std::move(displayName));
    }

    void SessionClient::disconnectFromHost() { protocolManager_.disconnectFromHost(); }
    ClientSnapshot SessionClient::getClientState() const { return protocolManager_.getClientState(); }

    ClientSnapshot SessionClient::toView() const
    {
        return getClientState();
    }

    std::future<nlohmann::json> SessionClient::openSheet(std::string id)
    {
        return ClientSheetManager::openSheet(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::updateSheet(std::string id, nlohmann::json changes)
    {
        return ClientSheetManager::updateSheet(protocolManager_, std::move(id), std::move(changes));
    }

    std::future<nlohmann::json> SessionClient::closeSheet(std::string id)
    {
        return ClientSheetManager::closeSheet(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::createSheet(std::string name, std::optional<std::string> parent)
    {
        return ClientSheetManager::createSheet(protocolManager_, std::move(name), std::move(parent));
    }

    std::future<nlohmann::json> SessionClient::createFolder(std::string name, std::optional<std::string> parent)
    {
        return ClientSheetManager::createFolder(protocolManager_, std::move(name), std::move(parent));
    }

    std::future<nlohmann::json> SessionClient::deleteSheet(std::string id)
    {
        return ClientSheetManager::deleteSheet(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::deleteFolder(std::string id)
    {
        return ClientSheetManager::deleteFolder(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::moveSheetEntry(std::string id, std::optional<std::string> folder)
    {
        return ClientSheetManager::moveSheetEntry(protocolManager_, std::move(id), std::move(folder));
    }

    std::future<nlohmann::json> SessionClient::setSheetAccess(std::string id, UserId user, std::optional<SessionSheetAccess> access)
    {
        return ClientSheetManager::setSheetAccess(protocolManager_, std::move(id), std::move(user), std::move(access));
    }

    std::future<nlohmann::json> SessionClient::createRoom(std::string room)
    {
        return ClientRoomManager::createRoom(protocolManager_, std::move(room));
    }

    std::future<nlohmann::json> SessionClient::createRoom(std::string room, int width, int height)
    {
        return ClientRoomManager::createRoom(protocolManager_, std::move(room), width, height);
    }

    std::future<nlohmann::json> SessionClient::deleteRoom(std::string room)
    {
        return ClientRoomManager::deleteRoom(protocolManager_, std::move(room));
    }

    std::future<nlohmann::json> SessionClient::moveUserToRoom(UserId user, std::string room)
    {
        return ClientRoomManager::moveUserToRoom(protocolManager_, std::move(user), std::move(room));
    }

    std::future<nlohmann::json> SessionClient::expandRoom(std::string room, RoomSide side, int count)
    {
        return ClientRoomManager::expandRoom(protocolManager_, std::move(room), side, count);
    }

    std::future<nlohmann::json> SessionClient::getPermissions(std::optional<UserId> user)
    {
        return ClientPermissionManager::getPermissions(protocolManager_, std::move(user));
    }

    std::future<nlohmann::json> SessionClient::updatePermissions(UserId user, PermissionSet grant, PermissionSet revoke)
    {
        return ClientPermissionManager::updatePermissions(protocolManager_, std::move(user), grant, revoke);
    }

    std::future<nlohmann::json> SessionClient::applyPermissionPreset(UserId user, PermissionPreset preset)
    {
        return ClientPermissionManager::applyPermissionPreset(protocolManager_, std::move(user), preset);
    }

    std::future<nlohmann::json> SessionClient::getSessionInfo()
    {
        return protocolManager_.getSessionInfo();
    }

    std::future<nlohmann::json> SessionClient::getParticipants()
    {
        return protocolManager_.getParticipants();
    }

    void SessionClient::on_event(std::string_view name, ClientProtocol::EventCallback callback) { protocolManager_.on_event(name, std::move(callback)); }
}
