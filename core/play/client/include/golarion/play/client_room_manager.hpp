#pragma once

#include "golarion/play/room.hpp"
#include "golarion/play/user_id.hpp"
#include <future>
#include <nlohmann/json_fwd.hpp>
#include <memory>
#include <vector>

namespace golarion::play
{
    struct SessionRoomView : Room
    {
        int playerCount = 0;
    };

    struct SessionRoomList
    {
        std::vector<SessionRoomView> rooms;
        std::size_t currentIndex = 0;
        const SessionRoomView &currentRoom() const { return rooms.at(currentIndex); }
    };

    class ClientProtocol;
    class ClientRoomManager final
    {
    public:
        static std::future<nlohmann::json> createRoom(ClientProtocol &protocol, std::string room);
        static std::future<nlohmann::json> createRoom(ClientProtocol &protocol, std::string room, int width, int height);
        static std::future<nlohmann::json> deleteRoom(ClientProtocol &protocol, std::string room);
        static std::future<nlohmann::json> moveUserToRoom(ClientProtocol &protocol, UserId user, std::string room);
        static std::future<nlohmann::json> expandRoom(ClientProtocol &protocol, std::string room, RoomSide side, int count);

        void applyList(const nlohmann::json &payload);
        std::shared_ptr<const SessionRoomList> toView() const { return view_; }
    private:
        std::shared_ptr<const SessionRoomList> view_;
    };
}
