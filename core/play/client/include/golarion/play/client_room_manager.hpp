#pragma once

#include "golarion/play/room.hpp"
#include "golarion/play/user_id.hpp"
#include <future>
#include <filesystem>
#include <set>
#include <nlohmann/json_fwd.hpp>
#include <memory>
#include <map>
#include <optional>
#include <vector>

namespace golarion::play
{
    struct SessionRoomList
    {
        std::vector<Room> rooms;
        std::optional<std::map<UserId, std::string>> userRooms;
        // An immutable snapshot keeps its completed image files alive.
        std::map<std::string, std::shared_ptr<const std::filesystem::path>> imageFiles;
        std::set<std::string> unavailableImages;
        std::size_t currentIndex = 0;
        const Room &currentRoom() const { return rooms.at(currentIndex); }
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
        static std::future<nlohmann::json> addRoomAnnotation(ClientProtocol &protocol, std::string room, RoomAnnotation annotation);
        static std::future<nlohmann::json> transformRoomText(ClientProtocol &protocol, std::string room, std::string id, RoomPoint anchor, double size);
        static std::future<nlohmann::json> transformRoomStroke(ClientProtocol &protocol, std::string room, std::string id, RoomPoint anchor, double width);
        static std::future<nlohmann::json> placeRoomImage(ClientProtocol &protocol, std::string room, std::string id, double x, double y, double width, double height, RoomLayer layer = RoomLayer::Map);
        static std::future<nlohmann::json> setRoomImageLayer(ClientProtocol &protocol, std::string room, std::string placementId, RoomLayer layer);
        static std::future<nlohmann::json> updateToken(ClientProtocol &protocol, std::string room, std::string placementId, TokenAction action, nlohmann::json value);
        static std::future<nlohmann::json> moveRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double x, double y);
        static std::future<nlohmann::json> resizeRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double width, double height);
        static std::future<nlohmann::json> rotateRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double angle);
        static std::future<nlohmann::json> reorderRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, LayerStep step);
        static std::future<nlohmann::json> flipRoomImage(ClientProtocol &protocol, std::string room, std::string placementId);
        static std::future<nlohmann::json> deleteRoomImage(ClientProtocol &protocol, std::string room, std::string placementId);

        void applyList(const nlohmann::json &payload);
        std::shared_ptr<const SessionRoomList> toView() const { return view_; }
    private:
        friend class ClientProtocol;
        struct Download {
            std::string room, id;
            std::shared_ptr<const std::filesystem::path> file;
            std::size_t offset = 0, total = 0;
        };
        std::optional<Download> download_;
        std::optional<nlohmann::json> nextMediaRequest();
        bool acceptMediaReply(const nlohmann::json *result);
        std::shared_ptr<const SessionRoomList> view_;
    };
}
