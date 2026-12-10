#include "golarion/play/server_protocol.hpp"

namespace golarion::play
{
    void ServerProtocol::setSheetListProvider(std::function<nlohmann::json(const UserId &)> provider, std::function<void(const UserId &)> releaseUser, std::function<void()> flushUpdates)
    {
        const std::lock_guard lock(executionMutex_);
        sheetListProvider_ = std::move(provider);
        releaseUserSheets_ = std::move(releaseUser);
        flushSheetUpdates_ = std::move(flushUpdates);
    }

    void ServerProtocol::setAudioProvider(RoomListProjection provider) { audioProvider_ = std::move(provider); }
    void ServerProtocol::publishAudio() noexcept { publishLists("audio.list", audioProvider_, &Peer::lastAudio); }

    void ServerProtocol::setRoomListProvider(RoomListProvider provider)
    {
        const std::lock_guard lock(executionMutex_);
        roomListProvider_ = std::move(provider);
    }

    void ServerProtocol::publishSheetLists() noexcept { publishLists("library.list", sheetListProvider_, &Peer::lastSheetList); }
    void ServerProtocol::publishRoomLists() noexcept
    {
        try
        {
            const std::lock_guard lock(executionMutex_);
            if (roomListProvider_)
            {
                auto connected = getParticipants();
                {
                    const std::lock_guard peers(connectionsMutex_);
                    std::erase_if(connected.participants, [this](const auto &p) { return !activeConnections_.contains(p.userId); });
                }
                publishLists("rooms.list", roomListProvider_(connected), &Peer::lastRoomList);
            }
        }
        catch (...) { failEventDelivery(); }
    }

    void ServerProtocol::publishLists(std::string_view event, const std::function<nlohmann::json(const UserId &)> &provider, nlohmann::json Peer::*cache) noexcept
    {
        try
        {
            const std::lock_guard lock(executionMutex_);
            if (!provider) return;
            std::vector<std::pair<UserId, ConnectionId>> recipients;
            {
                const std::lock_guard peers(connectionsMutex_);
                recipients.assign(activeConnections_.begin(), activeConnections_.end());
            }
            for (const auto &[user, id] : recipients)
            {
                try
                {
                    auto tree = provider(user);
                    {
                        const std::lock_guard peers(connectionsMutex_);
                        if (connections_.at(id).*cache == tree) continue;
                    }
                    if (sendEvent(user, event, tree))
                    {
                        const std::lock_guard peers(connectionsMutex_);
                        connections_.at(id).*cache = std::move(tree);
                    }
                }
                catch (...) { failEventDelivery(user); }
            }
        }
        catch (...) { failEventDelivery(); }
    }
}
