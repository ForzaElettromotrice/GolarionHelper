#pragma once

#include "golarion/play/room.hpp"
#include "golarion/play/user_id.hpp"
#include <filesystem>
#include <functional>
#include <unordered_map>
#include <string_view>
#include <vector>

namespace golarion::play
{
    class ServerProtocol;
    class PermissionManager;
    class CampaignLibrary;
    class SheetManager;

    class RoomManager final
    {
    public:
        RoomManager() = default;
        RoomManager(const std::filesystem::path &campaignDirectory, const CampaignLibrary &library);
        const std::vector<Room> &rooms() const noexcept { return rooms_; }
        void expand(RoomSide side, int count, std::string_view room);
        void registerCommands(ServerProtocol &protocol, const PermissionManager &permissions, const CampaignLibrary &library, SheetManager *sheets = nullptr);
        bool forgetLibraryEntries(const std::vector<std::string> &ids);

    private:
        void saveRooms() const;
        void editRooms(const std::function<void()> &apply);
        std::filesystem::path archive_;
        std::vector<Room> rooms_{{"home"}};
        std::unordered_map<UserId, std::string> currentRooms_;
    };
}
