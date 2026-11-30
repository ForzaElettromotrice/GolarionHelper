#include "golarion/play/server_protocol.hpp"

namespace golarion::play
{
    void ServerProtocol::setSheetListProvider(std::function<nlohmann::json(const UserId &)> provider)
    {
        const std::lock_guard lock(executionMutex_);
        sheetListProvider_ = std::move(provider);
    }

    void ServerProtocol::publishSheetLists() noexcept
    {
        try
        {
            const std::lock_guard lock(executionMutex_);
            if (!sheetListProvider_) return;
            std::vector<std::pair<UserId, ConnectionId>> recipients;
            {
                const std::lock_guard peers(connectionsMutex_);
                recipients.assign(activeConnections_.begin(), activeConnections_.end());
            }
            for (const auto &[user, id] : recipients)
            {
                try
                {
                    auto tree = sheetListProvider_(user);
                    {
                        const std::lock_guard peers(connectionsMutex_);
                        if (connections_.at(id).lastSheetList == tree) continue;
                    }
                    if (sendEvent(user, "sheets.list", tree))
                    {
                        const std::lock_guard peers(connectionsMutex_);
                        connections_.at(id).lastSheetList = std::move(tree);
                    }
                }
                catch (...) { failEventDelivery(user); }
            }
        }
        catch (...) { failEventDelivery(); }
    }
}
