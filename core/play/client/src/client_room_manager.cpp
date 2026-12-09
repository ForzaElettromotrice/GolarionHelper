#include "client_wire.hpp"
#include <nlohmann/json.hpp>
#include "golarion/play/client_room_manager.hpp"
#include "golarion/play/protocol_error.hpp"
#include <limits>
#include <unordered_set>

namespace golarion::play
{
    void ClientRoomManager::applyList(const nlohmann::json &payload)
    {
        const auto invalid = [] { return ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid rooms.list snapshot"); };
        try {
            const auto &current = payload.at("currentRoom").get_ref<const std::string &>();
            const auto &rows = payload.at("rooms").get_ref<const nlohmann::json::array_t &>();
            auto next = std::make_shared<SessionRoomList>();
            const bool managed = payload.contains("userRooms");
            if (!managed && rows.size() != 1) throw invalid();
            std::unordered_set<std::string> names;
            for (const auto &row : rows)
            {
                const auto integer = [&](const char *key) {
                    const auto &v = row.at(key);
                    if (!v.is_number_integer() || (v.is_number_unsigned()
                        ? v.get<std::uint64_t>() > std::numeric_limits<int>::max()
                        : v.get<std::int64_t>() < std::numeric_limits<int>::min() || v.get<std::int64_t>() > std::numeric_limits<int>::max())) throw invalid();
                    return v.get<int>();
                };
                Room room{row.at("name").get<std::string>(), integer("left"), integer("right"), integer("top"), integer("bottom")};
                if (room.name.empty() || !names.insert(room.name).second || room.left > room.right || room.top > room.bottom) throw invalid();
                if (room.name == current) next->currentIndex = next->rooms.size();
                next->rooms.push_back(std::move(room));
            }
            if (!names.contains(current)) throw invalid();
            if (managed)
            {
                auto &positions = next->userRooms.emplace();
                for (const auto &[id, value] : payload.at("userRooms").get_ref<const nlohmann::json::object_t &>())
                {
                    const auto &room = value.get_ref<const std::string &>();
                    if (id.empty() || !names.contains(room)) throw invalid();
                    positions.emplace(id, room);
                }
            }
            view_ = std::move(next);
        } catch (const nlohmann::json::exception &) { throw invalid(); }
    }

    std::future<nlohmann::json> ClientRoomManager::createRoom(ClientProtocol &protocol, std::string room)
    {
        return ClientWire::request(protocol, "rooms.create", {{"room", room}});
    }

    std::future<nlohmann::json> ClientRoomManager::createRoom(ClientProtocol &protocol, std::string room, int width, int height)
    {
        return ClientWire::request(protocol, "rooms.create", {{"room", room}, {"width", width}, {"height", height}});
    }

    std::future<nlohmann::json> ClientRoomManager::deleteRoom(ClientProtocol &protocol, std::string room)
    {
        return ClientWire::request(protocol, "rooms.delete", {{"room", room}});
    }

    std::future<nlohmann::json> ClientRoomManager::moveUserToRoom(ClientProtocol &protocol, UserId user, std::string room)
    {
        return ClientWire::request(protocol, "rooms.moveUser", {{"targetUserId", user}, {"room", room}});
    }

    std::future<nlohmann::json> ClientRoomManager::expandRoom(ClientProtocol &protocol, std::string room, RoomSide side, int count)
    {
        const char *name;
        switch (side)
        {
            case RoomSide::Top: name = "top"; break;
            case RoomSide::Right: name = "right"; break;
            case RoomSide::Bottom: name = "bottom"; break;
            case RoomSide::Left: name = "left"; break;
            default: throw std::invalid_argument("Unknown room side");
        }
        return ClientWire::request(protocol, "rooms.expand", {{"room", std::move(room)}, {"side", name}, {"count", count}});
    }
}
