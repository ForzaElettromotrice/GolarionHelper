#include "golarion/play/room_manager.hpp"
#include "golarion/play/server_protocol.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace golarion::play
{
    void Room::expand(RoomSide side, int count)
    {
        if (count <= 0) throw std::invalid_argument("Room expansion count must be positive");
        const auto shift = [count](int &edge, bool increase) {
            if (increase ? edge > std::numeric_limits<int>::max() - count : edge < std::numeric_limits<int>::min() + count)
                throw std::invalid_argument("Room coordinate out of range");
            edge += increase ? count : -count;
        };
        switch (side)
        {
            case RoomSide::Top: return shift(top, false);
            case RoomSide::Right: return shift(right, true);
            case RoomSide::Bottom: return shift(bottom, true);
            case RoomSide::Left: return shift(left, false);
        }
        throw std::invalid_argument("Unknown room side");
    }

    void RoomManager::expand(RoomSide side, int count, std::string_view room)
    {
        for (auto &entry : rooms_)
            if (entry.name == room) return entry.expand(side, count);
        throw std::invalid_argument("Unknown room");
    }

    void RoomManager::registerCommands(ServerProtocol &protocol, const PermissionManager &permissions)
    {
        using Json = nlohmann::json;
        const auto roomName = [](const Json &p, std::size_t fields) -> const std::string & {
            if (!p.is_object() || p.size() != fields || !p.contains("room") || !p["room"].is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a room name");
            const auto &name = p["room"].get_ref<const std::string &>();
            if (name.find_first_not_of(" \t\r\n") == std::string::npos)
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Room name cannot be blank");
            return name;
        };
        protocol.setRoomListProvider([this, &permissions](const ParticipantsSnapshot &connected) {
            std::unordered_map<std::string, int> counts;
            for (const auto &player : connected.participants)
                if (!player.isHost) ++counts[currentRooms_.try_emplace(player.userId, "home").first->second];
            return [this, &permissions, counts = std::move(counts)](const UserId &user) {
                const auto &current = currentRooms_.try_emplace(user, "home").first->second;
                const bool all = permissions.hasPermission(user, Permission::RoomManager);
                auto rows = Json::array();
                for (const auto &room : rooms_)
                    if (all || room.name == current)
                        rows.push_back({{"name", room.name}, {"left", room.left}, {"right", room.right}, {"top", room.top}, {"bottom", room.bottom},
                            {"playerCount", counts.contains(room.name) ? counts.at(room.name) : 0}});
                return Json{{"currentRoom", current}, {"rooms", std::move(rows)}};
            };
        });
        protocol.add_command("rooms.create", Permission::RoomManager, [this, &protocol, roomName](const CommandContext &, const Json &p) {
            const bool sized = p.contains("width") || p.contains("height");
            const auto &name = roomName(p, sized ? 3 : 1);
            Room room{name};
            if (sized)
            {
                const auto dimension = [&](const char *key) {
                    const auto it = p.find(key);
                    if (it == p.end() || !it->is_number_integer() || *it <= 0 ||
                        it->get<std::uint64_t>() > std::numeric_limits<int>::max())
                        throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected positive integer width and height");
                    return it->get<int>();
                };
                room.right = dimension("width") - 1;
                room.bottom = dimension("height") - 1;
            }
            if (std::ranges::find(rooms_, name, &Room::name) != rooms_.end())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Room already exists");
            rooms_.push_back(std::move(room));
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.delete", Permission::RoomManager, [this, &protocol, roomName](const CommandContext &, const Json &p) {
            const auto &name = roomName(p, 1);
            if (name == "home") throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Cannot delete the home room");
            const auto room = std::ranges::find(rooms_, name, &Room::name);
            if (room == rooms_.end()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            for (auto &[user, current] : currentRooms_)
                if (current == name) current = "home";
            rooms_.erase(room);
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.moveUser", Permission::RoomManager, [this, &protocol, &permissions, roomName](const CommandContext &, const Json &p) {
            const auto &name = roomName(p, 2);
            if (!p.contains("targetUserId") || !p["targetUserId"].is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected targetUserId");
            const auto &user = p["targetUserId"].get_ref<const UserId &>();
            if (std::ranges::find(rooms_, name, &Room::name) == rooms_.end())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            try { static_cast<void>(permissions.getPermissions(user)); }
            catch (const std::invalid_argument &) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown user"); }
            currentRooms_.insert_or_assign(user, name);
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.expand", Permission::RoomManager, [this, &protocol](const CommandContext &, const Json &p) {
            if (!p.is_object() || p.size() != 3 || !p.contains("room") || !p["room"].is_string()
                || !p.contains("side") || !p.contains("count") || !p["count"].is_number_integer()
                || p["count"] <= 0 || p["count"].get<std::uint64_t>() > std::numeric_limits<int>::max())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected room, side and a positive integer count");
            RoomSide side;
            if (p["side"] == "top") side = RoomSide::Top;
            else if (p["side"] == "right") side = RoomSide::Right;
            else if (p["side"] == "bottom") side = RoomSide::Bottom;
            else if (p["side"] == "left") side = RoomSide::Left;
            else throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room side");
            try { expand(side, p["count"].get<int>(), p["room"].get_ref<const std::string &>()); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
            protocol.publishRoomLists();
            return p;
        });
    }
}
