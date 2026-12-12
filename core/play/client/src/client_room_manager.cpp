#include "client_wire.hpp"
#include <nlohmann/json.hpp>
#include "golarion/play/client_room_manager.hpp"
#include "golarion/play/protocol_error.hpp"
#include "room_json.hpp"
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
                Room room = detail::readRoom(row);
                for (std::size_t i = 0; i < room.images.size(); ++i)
                    if (const auto &image = row.at("images").at(i); image.contains("sheetId"))
                        room.images[i].writableSheetId = image.at("sheetId").get<std::string>();
                if (!names.insert(room.name).second) throw invalid();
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
            std::unordered_set<std::string> visible;
            for (const auto &room : next->rooms) for (const auto &image : room.images) visible.insert(image.imageId);
            if (view_) for (const auto &id : visible) {
                if (const auto it = view_->imageFiles.find(id); it != view_->imageFiles.end()) next->imageFiles.emplace(*it);
                if (view_->unavailableImages.contains(id)) next->unavailableImages.insert(id);
            }
            if (download_ && (!visible.contains(download_->id))) download_.reset();
            view_ = std::move(next);
        } catch (const std::invalid_argument &) { throw invalid(); }
        catch (const nlohmann::json::exception &) { throw invalid(); }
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

    std::future<nlohmann::json> ClientRoomManager::transformRoomText(ClientProtocol &protocol, std::string room, std::string id, RoomPoint anchor, double size)
    {
        return ClientWire::request(protocol, "rooms.transformText", {{"room", room}, {"id", id}, {"x", anchor.x}, {"y", anchor.y}, {"size", size}});
    }
    std::future<nlohmann::json> ClientRoomManager::transformRoomStroke(ClientProtocol &protocol, std::string room, std::string id, RoomPoint anchor, double width)
    {
        return ClientWire::request(protocol, "rooms.transformStroke", {{"room", room}, {"id", id}, {"x", anchor.x}, {"y", anchor.y}, {"width", width}});
    }

    std::future<nlohmann::json> ClientRoomManager::addRoomAnnotation(ClientProtocol &protocol, std::string room, RoomAnnotation annotation)
    {
        return ClientWire::request(protocol, annotation.kind == AnnotationKind::Stroke ? "rooms.draw" : "rooms.addText", {{"room",room},{"annotation",detail::annotationJson(annotation)}});
    }

    std::future<nlohmann::json> ClientRoomManager::placeRoomImage(ClientProtocol &protocol, std::string room, std::string id, double x, double y, double width, double height, RoomLayer layer)
    {
        return ClientWire::request(protocol, "rooms.placeImage", {{"room", room}, {"layer", static_cast<int>(layer)}, {"id", id}, {"x", x}, {"y", y}, {"width", width}, {"height", height}});
    }

    std::future<nlohmann::json> ClientRoomManager::updateToken(ClientProtocol &protocol, std::string room, std::string placementId, TokenAction action, nlohmann::json value)
    {
        return ClientWire::request(protocol, "rooms.updateToken", {{"room", room}, {"placementId", placementId}, {"action", detail::tokenActionName(action)}, {"value", std::move(value)}});
    }

    std::future<nlohmann::json> ClientRoomManager::setRoomImageLayer(ClientProtocol &protocol, std::string room, std::string placementId, RoomLayer layer)
    {
        return ClientWire::request(protocol, "rooms.setImageLayer", {{"room", room}, {"placementId", placementId}, {"layer", static_cast<int>(layer)}});
    }

    std::future<nlohmann::json> ClientRoomManager::moveRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double x, double y)
    {
        return ClientWire::request(protocol, "rooms.moveImage", {{"room", room}, {"placementId", placementId}, {"x", x}, {"y", y}});
    }

    std::future<nlohmann::json> ClientRoomManager::resizeRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double width, double height)
    {
        return ClientWire::request(protocol, "rooms.resizeImage", {{"room", room}, {"placementId", placementId}, {"width", width}, {"height", height}});
    }

    std::future<nlohmann::json> ClientRoomManager::rotateRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, double angle)
    {
        return ClientWire::request(protocol, "rooms.rotateImage", {{"room", room}, {"placementId", placementId}, {"angle", angle}});
    }

    std::future<nlohmann::json> ClientRoomManager::reorderRoomImage(ClientProtocol &protocol, std::string room, std::string placementId, LayerStep step)
    {
        return ClientWire::request(protocol, "rooms.reorderImage", {{"room", room}, {"placementId", placementId}, {"direction", step == LayerStep::Forward ? "forward" : "backward"}});
    }

    std::future<nlohmann::json> ClientRoomManager::flipRoomImage(ClientProtocol &protocol, std::string room, std::string placementId)
    {
        return ClientWire::request(protocol, "rooms.flipImage", {{"room", room}, {"placementId", placementId}});
    }

    std::future<nlohmann::json> ClientRoomManager::deleteRoomImage(ClientProtocol &protocol, std::string room, std::string placementId)
    {
        return ClientWire::request(protocol, "rooms.deleteImage", {{"room", room}, {"placementId", placementId}});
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
