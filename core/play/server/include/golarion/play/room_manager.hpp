#pragma once

#include "golarion/play/room.hpp"
#include "golarion/play/user_id.hpp"
#include <unordered_map>
#include <string_view>
#include <vector>

namespace golarion::play
{
    class ServerProtocol;
    class PermissionManager;

    class RoomManager final
    {
    public:
        const std::vector<Room> &rooms() const noexcept { return rooms_; }
        void expand(RoomSide side, int count, std::string_view room);
        void registerCommands(ServerProtocol &protocol, const PermissionManager &permissions);

    private:
        std::vector<Room> rooms_{{"home"}};
        std::unordered_map<UserId, std::string> currentRooms_;
    };
}
