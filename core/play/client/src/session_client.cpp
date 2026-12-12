#include "golarion/play/session_client.hpp"

#include "golarion/play/client_permission_manager.hpp"
#include "golarion/play/campaign_library_client.hpp"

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

    std::future<nlohmann::json> SessionClient::importImage(std::filesystem::path file, std::optional<std::string> folder)
    {
        return CampaignLibraryClient::importImage(protocolManager_, std::move(file), std::move(folder));
    }

    std::future<nlohmann::json> SessionClient::importAudio(std::filesystem::path file, std::optional<std::string> folder)
    {
        return CampaignLibraryClient::importAudio(protocolManager_, std::move(file), std::move(folder));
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

    std::future<nlohmann::json> SessionClient::createLibraryEntry(LibraryCreateKind kind, std::string name, std::optional<std::string> parent)
    {
        return CampaignLibraryClient::create(protocolManager_, kind, std::move(name), std::move(parent));
    }

    std::future<nlohmann::json> SessionClient::duplicateLibrarySheet(std::string id)
    {
        return CampaignLibraryClient::duplicateSheet(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::deleteLibraryEntry(std::string id)
    {
        return CampaignLibraryClient::remove(protocolManager_, std::move(id));
    }

    std::future<nlohmann::json> SessionClient::moveLibraryEntry(std::string id, std::optional<std::string> folder)
    {
        return CampaignLibraryClient::move(protocolManager_, std::move(id), std::move(folder));
    }

    std::future<nlohmann::json> SessionClient::setLibraryAccess(std::string id, UserId user, std::optional<LibraryAccess> access)
    {
        return CampaignLibraryClient::setAccess(protocolManager_, std::move(id), std::move(user), std::move(access));
    }

    std::future<nlohmann::json> SessionClient::createRoom(std::string room)
    {
        return ClientRoomManager::createRoom(protocolManager_, std::move(room));
    }

    std::future<nlohmann::json> SessionClient::createRoom(std::string room, int width, int height)
    {
        return ClientRoomManager::createRoom(protocolManager_, std::move(room), width, height);
    }

    std::future<nlohmann::json> SessionClient::insertAudio(std::string asset, AudioInsert mode, std::string target) {
        return ClientAudioManager::insert(protocolManager_,std::move(asset),mode,std::move(target));
    }
    std::future<nlohmann::json> SessionClient::controlAudio(std::string id, PlaybackAction action, std::int64_t duration, std::int64_t position, bool loop, std::string target) {
        return ClientAudioManager::control(protocolManager_,std::move(id),action,duration,position,loop,std::move(target));
    }
    std::future<nlohmann::json> SessionClient::deleteRoom(std::string room)
    {
        return ClientRoomManager::deleteRoom(protocolManager_, std::move(room));
    }

    std::future<nlohmann::json> SessionClient::moveUserToRoom(UserId user, std::string room)
    {
        return ClientRoomManager::moveUserToRoom(protocolManager_, std::move(user), std::move(room));
    }

    std::future<nlohmann::json> SessionClient::transformRoomText(std::string room, std::string id, RoomPoint anchor, double size)
    {
        return ClientRoomManager::transformRoomText(protocolManager_, std::move(room), std::move(id), anchor, size);
    }
    std::future<nlohmann::json> SessionClient::transformRoomStroke(std::string room, std::string id, RoomPoint anchor, double width)
    {
        return ClientRoomManager::transformRoomStroke(protocolManager_, std::move(room), std::move(id), anchor, width);
    }

    std::future<nlohmann::json> SessionClient::addRoomAnnotation(std::string room, RoomAnnotation annotation)
    {
        return ClientRoomManager::addRoomAnnotation(protocolManager_, std::move(room), std::move(annotation));
    }

    std::future<nlohmann::json> SessionClient::placeRoomImage(std::string room, std::string id, double x, double y, double width, double height, RoomLayer layer)
    {
        return ClientRoomManager::placeRoomImage(protocolManager_, std::move(room), std::move(id), x, y, width, height, layer);
    }

    std::future<nlohmann::json> SessionClient::updateToken(std::string room, std::string placementId, TokenAction action, nlohmann::json value)
    {
        return ClientRoomManager::updateToken(protocolManager_, std::move(room), std::move(placementId), action, std::move(value));
    }

    std::future<nlohmann::json> SessionClient::setRoomImageLayer(std::string room, std::string placementId, RoomLayer layer)
    {
        return ClientRoomManager::setRoomImageLayer(protocolManager_, std::move(room), std::move(placementId), layer);
    }

    std::future<nlohmann::json> SessionClient::moveRoomImage(std::string room, std::string placementId, double x, double y)
    {
        return ClientRoomManager::moveRoomImage(protocolManager_, std::move(room), std::move(placementId), x, y);
    }

    std::future<nlohmann::json> SessionClient::resizeRoomImage(std::string room, std::string placementId, double width, double height)
    {
        return ClientRoomManager::resizeRoomImage(protocolManager_, std::move(room), std::move(placementId), width, height);
    }

    std::future<nlohmann::json> SessionClient::rotateRoomImage(std::string room, std::string placementId, double angle)
    {
        return ClientRoomManager::rotateRoomImage(protocolManager_, std::move(room), std::move(placementId), angle);
    }

    std::future<nlohmann::json> SessionClient::reorderRoomImage(std::string room, std::string placementId, LayerStep step)
    {
        return ClientRoomManager::reorderRoomImage(protocolManager_, std::move(room), std::move(placementId), step);
    }

    std::future<nlohmann::json> SessionClient::flipRoomImage(std::string room, std::string placementId)
    {
        return ClientRoomManager::flipRoomImage(protocolManager_, std::move(room), std::move(placementId));
    }

    std::future<nlohmann::json> SessionClient::deleteRoomImage(std::string room, std::string placementId)
    {
        return ClientRoomManager::deleteRoomImage(protocolManager_, std::move(room), std::move(placementId));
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
