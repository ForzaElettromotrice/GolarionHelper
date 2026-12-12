#include "golarion/play/room_manager.hpp"
#include "golarion/play/server_protocol.hpp"

#include "golarion/play/campaign_library.hpp"
#include "golarion/play/user_token.hpp"
#include "room_json.hpp"
#include "image_transfer.hpp"
#include "golarion/play/sheet_manager.hpp"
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
            if (entry.name == room) return editRooms([&] { entry.expand(side, count); });
        throw std::invalid_argument("Unknown room");
    }

    bool RoomManager::forgetLibraryEntries(const std::vector<std::string> &ids)
    {
        std::size_t removed = 0;
        for (auto &room : rooms_) {
            removed += std::erase_if(room.images, [&](const RoomImage &image) { return std::ranges::find(ids, image.imageId) != ids.end(); });
        }
        if (removed) {
            // The library has already durably deleted these IDs. Loading also filters such
            // references if this best-effort compaction fails or the host stops between writes.
            try { saveRooms(); } catch (const std::system_error &) {}
        }
        return removed != 0;
    }

    void RoomManager::registerCommands(ServerProtocol &protocol, const PermissionManager &permissions, const CampaignLibrary &library, SheetManager *sheets)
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
        const auto mediaId = [&library, sheets](const std::string &id) {
            return sheets && library.kindOf(id) == LibraryEntryKind::Sheet ? sheets->tokenMediaId(id) : id;
        };
        protocol.setRoomListProvider([this, &permissions, &library, mediaId, sheets](const ParticipantsSnapshot &connected) {
            auto positions = Json::object();
            for (const auto &player : connected.participants)
                positions[player.userId] = currentRooms_.try_emplace(player.userId, "home").first->second;
            return [this, &permissions, &library, mediaId, sheets, positions = std::move(positions)](const UserId &user) {
                const auto &current = currentRooms_.try_emplace(user, "home").first->second;
                const auto flags = permissions.getPermissions(user);
                const bool all = flags.hasAny(Permission::ObserveRooms | Permission::NavigateRooms | Permission::MoveParticipants | Permission::ManageRooms);
                const bool masterLayer = flags.hasAny(Permission::ViewMasterLayer | Permission::EditMasterLayer);
                auto rows = Json::array();
                for (const auto &room : rooms_)
                    if (all || room.name == current) {
                        auto row = detail::roomJson(room, masterLayer);
                        if (row.contains("images")) for (auto &image : row["images"]) {
                            const auto id = image.at("id").get<std::string>();
                            const auto media = mediaId(id);
                            if (media != id) {
                                const auto access = library.access(user, id);
                                if (access == LibraryAccess::Write) image["sheetId"] = id;
                                auto &t = image["token"];
                                if (t.is_null()) t = {{"name",""}, {"linked",true}, {"showName",true}, {"showHealth",true}};
                                const auto &[name, hp] = sheets->tokenSummary(id);
                                if (!t.at("showName").get<bool>() && access != LibraryAccess::Write) t["name"] = "";
                                else if (t["name"] == "") t["name"] = name;
                                if (!access || !t.at("showHealth").get<bool>()) t.erase("health");
                                else if (t.at("linked").get<bool>())
                                    t["health"] = {{"max",hp.maximum},{"current",hp.current},{"temporary",hp.temporary},{"nonLethal",hp.nonLethal}};
                            } else image.erase("token");
                            image["id"] = media;
                        }
                        rows.push_back(std::move(row));
                    }
                Json result{{"currentRoom", current}, {"rooms", std::move(rows)}};
                if (all) result["userRooms"] = positions;
                return result;
            };
        });
        protocol.add_command("rooms.create", Permission::ManageRooms, [this, &protocol, roomName](const CommandContext &, const Json &p) {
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
            editRooms([&] { rooms_.push_back(std::move(room)); });
            protocol.publishRoomLists();
            return p;
        });
        const auto number = [](const Json &p, const char *key) {
            const auto it = p.find(key);
            if (it == p.end() || !it->is_number()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected numeric image geometry");
            return it->get<double>();
        };
        const auto requireLayer = [this, &permissions](const UserId &user, const Room &room, RoomLayer layer, bool moveOnly = false) {
            const auto flags = permissions.getPermissions(user);
            const auto current = currentRooms_.find(user);
            const bool here = room.name == (current == currentRooms_.end() ? "home" : current->second);
            const auto edit = layer == RoomLayer::Map ? Permission::EditMapLayer :
                              layer == RoomLayer::Master ? Permission::EditMasterLayer : Permission::EditPlayerLayer;
            if (!(here || flags.hasAny(Permission::ObserveRooms | Permission::NavigateRooms | Permission::MoveParticipants | Permission::ManageRooms)) ||
                !(flags.hasAll(edit) || (moveOnly && here && layer == RoomLayer::Players && flags.hasAll(Permission::MovePlayerPieces))))
                throw ProtocolError(ProtocolErrorCode::Forbidden, "Layer edit not permitted");
        };
        const auto requestedLayer = [](const Json &p) {
            if (!p.contains("layer")) return RoomLayer::Map;
            try { return detail::readLayer(p.at("layer")); }
            catch (const std::invalid_argument &) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected layer 0, 1 or 2"); }
        };
        const auto requireAnnotationLayer = [this, requireLayer](const UserId &user, const Room &room, RoomLayer layer) {
            const auto current = currentRooms_.find(user);
            if (layer != RoomLayer::Players || room.name != (current == currentRooms_.end() ? "home" : current->second))
                requireLayer(user, room, layer);
        };
        const auto addAnnotation = [this, &protocol, requireAnnotationLayer, roomName](const CommandContext &ctx, const Json &p, AnnotationKind kind) {
            auto room = std::ranges::find(rooms_, roomName(p, 2), &Room::name);
            if (room == rooms_.end()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            auto a = detail::readAnnotation(p.at("annotation"), *room);
            if (a.kind != kind) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Annotation kind mismatch");
            requireAnnotationLayer(*ctx.userId, *room, a.layer);
            std::size_t points = a.points.size(), bytes = a.text.size(), count = 1;
            for (const auto &r : rooms_) for (const auto &existing : r.annotations) {
                points += existing.points.size(); bytes += existing.text.size(); ++count;
            }
            if (points > 16384 || bytes > 65536 || count > 1024) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Campaign annotation limit reached");
            a.id = UserToken::generate().value();
            editRooms([&] { room->annotations.push_back(a); });
            protocol.publishRoomLists();
            return Json{{"id", a.id}};
        };
        protocol.add_command("rooms.draw", Permission::DrawRoom, [addAnnotation](const CommandContext &ctx, const Json &p) { return addAnnotation(ctx, p, AnnotationKind::Stroke); });
        protocol.add_command("rooms.addText", Permission::AddRoomText, [addAnnotation](const CommandContext &ctx, const Json &p) { return addAnnotation(ctx, p, AnnotationKind::Text); });
        const auto transformAnnotation = [this, &protocol, roomName, requireAnnotationLayer](const CommandContext &ctx, const Json &p, AnnotationKind kind) {
            auto room = std::ranges::find(rooms_, roomName(p, 5), &Room::name);
            if (room == rooms_.end()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            auto it = std::ranges::find(room->annotations, p.at("id").get<std::string>(), &RoomAnnotation::id);
            if (it == room->annotations.end() || it->kind != kind) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room annotation");
            requireAnnotationLayer(*ctx.userId, *room, it->layer);
            auto data = detail::annotationJson(*it);
            if (kind == AnnotationKind::Text) {
                data["points"] = Json::array({Json::array({p.at("x"), p.at("y")})});
                data["size"] = p.at("size");
            } else {
                const double x = p.at("x"), y = p.at("y"), width = p.at("width");
                const double scale = width / it->strokeWidth;
                const auto anchor = it->points.front();
                data["points"] = Json::array();
                for (auto point : it->points)
                    data["points"].push_back({x + (point.x-anchor.x)*scale, y + (point.y-anchor.y)*scale});
                data["width"] = width;
            }
            auto updated = detail::readAnnotation(data, *room);
            editRooms([&] { *it = std::move(updated); });
            protocol.publishRoomLists();
            return Json{{"id", p.at("id")}};
        };
        protocol.add_command("rooms.transformText", Permission::AddRoomText, [transformAnnotation](const CommandContext &ctx, const Json &p) { return transformAnnotation(ctx, p, AnnotationKind::Text); });
        protocol.add_command("rooms.transformStroke", Permission::DrawRoom, [transformAnnotation](const CommandContext &ctx, const Json &p) { return transformAnnotation(ctx, p, AnnotationKind::Stroke); });
        protocol.add_command("rooms.placeImage", Permission::Any, [this, &protocol, &library, sheets, roomName, number, requestedLayer, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto &name = roomName(p, p.contains("layer") ? 7 : 6);
            const auto layer = requestedLayer(p);
            auto room = std::ranges::find(rooms_, name, &Room::name);
            if (room == rooms_.end() || !p.contains("id") || !p["id"].is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected room and image ID");
            const auto id = p["id"].get<std::string>();
            requireLayer(*ctx.userId, *room, layer);
            if (!library.access(*ctx.userId, id)) throw ProtocolError(ProtocolErrorCode::Forbidden, "Image is not readable");
            if (sheets && library.kindOf(id) == LibraryEntryKind::Sheet) {
                if (!sheets->token(id)) throw ProtocolError(ProtocolErrorCode::SheetTokenMissing, "Sheet has no token");
                if (sheets->token(id)->bytes.size() > detail::ImageLimitBytes) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Token is too large");
            } else if (library.kindOf(id) != LibraryEntryKind::Image) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a library image");
            const auto x = number(p, "x"), y = number(p, "y"), width = number(p, "width"), height = number(p, "height");
            if (!room->overlapsImage(x, y, width, height)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Image must overlap the room");
            std::size_t count = 0;
            for (const auto &entry : rooms_) count += entry.images.size();
            if (count >= 4096) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Too many placed images");
            const auto placementId = UserToken::generate().value();
            editRooms([&] { room->images.push_back({id, placementId, x, y, width, height, 0, false, layer}); });
            protocol.publishRoomLists();
            return Json{{"placementId", placementId}, {"room", name}, {"id", id}, {"x", p.at("x")}, {"y", y}, {"width", width}, {"height", height}};
        });
        const auto placement = [this, roomName](const Json &p, std::size_t fields) {
            const auto room = std::ranges::find(rooms_, roomName(p, fields), &Room::name);
            if (room == rooms_.end() || !p.contains("placementId") || !p["placementId"].is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected room and placement ID");
            const auto image = std::ranges::find(room->images, p["placementId"].get_ref<const std::string &>(), &RoomImage::placementId);
            if (image == room->images.end()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown image placement");
            return std::pair{room, image};
        };
        protocol.add_command("rooms.updateToken", Permission::Any, [this, &protocol, &permissions, &library, sheets, placement](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 4);
            const auto user = *ctx.userId;
            const auto flags = permissions.getPermissions(user);
            const auto current = currentRooms_.find(user);
            if (!sheets || library.kindOf(image->imageId) != LibraryEntryKind::Sheet || library.access(user, image->imageId) != LibraryAccess::Write ||
                (room->name != (current == currentRooms_.end() ? "home" : current->second) && !flags.hasAny(Permission::ObserveRooms | Permission::NavigateRooms | Permission::MoveParticipants | Permission::ManageRooms)) ||
                (image->layer == RoomLayer::Master && !flags.hasAny(Permission::ViewMasterLayer | Permission::EditMasterLayer)))
                throw ProtocolError(ProtocolErrorCode::Forbidden, "Token is not editable");
            auto t = image->token.value_or(TokenDisplay{});
            const auto invalid = [] { return ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid token change"); };
            const auto &action = p.at("action"), &value = p.at("value");
            if (action == "name" && value.is_string() && value.get_ref<const std::string &>().size() <= 256) value.get_to(t.name);
            else if (action == "showName" && value.is_boolean()) value.get_to(t.showName);
            else if (action == "showHealth" && value.is_boolean()) value.get_to(t.showHealth);
            else if (action == "linked" && value.is_boolean()) {
                if (t.linked && !value.get<bool>()) t.health = sheets->tokenSummary(image->imageId).second;
                value.get_to(t.linked);
                if (t.linked) t.health.reset();
            } else if ((action == "heal" || action == "damage" || action == "nonLethal") && !t.linked && t.health && value.is_number_integer() && value > 0 && value <= std::numeric_limits<int>::max()) {
                int amount = value.get<int>();
                auto &h = *t.health;
                if (action == "heal") {
                    h.current = static_cast<int>(std::min<long long>(h.maximum, static_cast<long long>(h.current) + amount));
                    h.nonLethal -= std::min(amount, h.nonLethal);
                } else {
                    const int absorbed = std::min(h.temporary, amount);
                    h.temporary -= absorbed;
                    amount -= absorbed;
                    if (action == "nonLethal") {
                        const int applied = std::min(amount, std::max(0, h.maximum - std::min(h.nonLethal, h.maximum)));
                        h.nonLethal += applied;
                        amount -= applied;
                    }
                    if (h.current < std::numeric_limits<int>::min() + amount) throw invalid();
                    h.current -= amount;
                }
            } else throw invalid();
            editRooms([&] { image->token = std::move(t); });
            protocol.publishRoomLists();
            return Json::object();
        });
        protocol.add_command("rooms.moveImage", Permission::Any, [this, &protocol, placement, number, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 4);
            requireLayer(*ctx.userId, *room, image->layer, true);
            const auto x = number(p, "x"), y = number(p, "y");
            if (!room->overlapsImage(x, y, image->width, image->height, image->angle)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Image must overlap the room");
            editRooms([&] { image->x = x; image->y = y; });
            protocol.publishRoomLists();
            return p;
        });

        protocol.add_command("rooms.resizeImage", Permission::Any, [this, &protocol, placement, number, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 4);
            requireLayer(*ctx.userId, *room, image->layer);
            const auto width = number(p, "width"), height = number(p, "height");
            if (!room->overlapsImage(image->x, image->y, width, height, image->angle)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Image must overlap the room");
            editRooms([&] { image->width = width; image->height = height; });
            protocol.publishRoomLists();
            return p;
        });
        const auto orient = [this, &protocol](Room &room, RoomImage &image, double degrees, bool flipped) {
            if (!std::isfinite(degrees)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a finite angle");
            double angle = std::fmod(degrees, 360.0);
            if (angle < 0) angle += 360;
            if (angle == 360) angle = 0;
            if (!room.overlapsImage(image.x, image.y, image.width, image.height, angle))
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Image must overlap the room");
            editRooms([&] { image.angle = angle; image.flipped = flipped; });
            protocol.publishRoomLists();
        };
        protocol.add_command("rooms.rotateImage", Permission::Any, [placement, number, orient, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 3);
            requireLayer(*ctx.userId, *room, image->layer);
            orient(*room, *image, number(p, "angle"), image->flipped);
            return p;
        });
        protocol.add_command("rooms.flipImage", Permission::Any, [placement, orient, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 2);
            requireLayer(*ctx.userId, *room, image->layer);
            orient(*room, *image, -image->angle, !image->flipped);
            return p;
        });
        protocol.add_command("rooms.setImageLayer", Permission::Any, [this, &protocol, placement, requestedLayer, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 3);
            requireLayer(*ctx.userId, *room, image->layer);
            if (!p.contains("layer")) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a layer");
            const auto layer = requestedLayer(p);
            requireLayer(*ctx.userId, *room, layer);
            if (image->layer == layer) return p;
            editRooms([&] {
                image->layer = layer;
                std::rotate(image, image + 1, room->images.end());
            });
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.reorderImage", Permission::Any, [this, &protocol, placement, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 3);
            requireLayer(*ctx.userId, *room, image->layer);
            const auto direction = p.find("direction");
            if (direction == p.end() || (*direction != "forward" && *direction != "backward"))
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected forward or backward layer direction");
            const auto step = *direction == "forward" ? LayerStep::Forward : LayerStep::Backward;
            auto neighbour = image;
            do {
                if (step == LayerStep::Forward) {
                    if (++neighbour == room->images.end()) return p;
                } else {
                    if (neighbour == room->images.begin()) return p;
                    --neighbour;
                }
            } while (neighbour->layer != image->layer);
            editRooms([&] { std::iter_swap(image, neighbour); });
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.deleteImage", Permission::Any, [this, &protocol, placement, requireLayer](const CommandContext &ctx, const Json &p) {
            const auto [room, image] = placement(p, 2);
            requireLayer(*ctx.userId, *room, image->layer);
            editRooms([&] { room->images.erase(image); });
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.imageChunk", Permission::Any, [this, &library, &permissions, mediaId, sheets, roomName](const CommandContext &ctx, const Json &p) {
            const auto &name = roomName(p, 3);
            const auto room = std::ranges::find(rooms_, name, &Room::name);
            if (!p.contains("id") || !p["id"].is_string() || !p.contains("offset") || !p["offset"].is_number_unsigned() ||
                p["offset"] >= CampaignLibrary::MaximumImageBytes) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid image range");
            const auto id = p["id"].get<std::string>();
            const auto current = currentRooms_.find(*ctx.userId);
            const auto flags = permissions.getPermissions(*ctx.userId);
            if (room == rooms_.end() || (name != (current == currentRooms_.end() ? "home" : current->second) &&
                !flags.hasAny(Permission::ObserveRooms | Permission::NavigateRooms | Permission::MoveParticipants | Permission::ManageRooms)))
                throw ProtocolError(ProtocolErrorCode::Forbidden, "Media is not assigned to your room");
            const auto placement = std::ranges::find_if(room->images, [&](const RoomImage &image) {
                return (image.layer != RoomLayer::Master || flags.hasAny(Permission::ViewMasterLayer | Permission::EditMasterLayer)) && mediaId(image.imageId) == id;
            });
            if (placement == room->images.end()) throw ProtocolError(ProtocolErrorCode::Forbidden, "Media is not assigned to your room");
            const auto offset = p["offset"].get<std::size_t>();
            CampaignLibrary::ImageChunk chunk;
            if (sheets && library.kindOf(placement->imageId) == LibraryEntryKind::Sheet) {
                const auto &token = sheets->token(placement->imageId);
                if (!token || offset >= token->bytes.size()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid token range");
                chunk.total = token->bytes.size();
                chunk.bytes.assign(reinterpret_cast<const char *>(token->bytes.data() + offset), std::min(detail::ImageChunkBytes, chunk.total-offset));
            } else chunk = library.readMediaChunk(id, offset, LibraryEntryKind::Image);
            constexpr char digits[] = "0123456789abcdef";
            std::string hex;
            hex.reserve(chunk.bytes.size()*2);
            for (unsigned char c : chunk.bytes) { hex += digits[c >> 4]; hex += digits[c & 15]; }
            return Json{{"data", std::move(hex)}, {"total", chunk.total}};
        });
        protocol.add_command("rooms.delete", Permission::ManageRooms, [this, &protocol, roomName](const CommandContext &, const Json &p) {
            const auto &name = roomName(p, 1);
            if (name == "home") throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Cannot delete the home room");
            const auto room = std::ranges::find(rooms_, name, &Room::name);
            if (room == rooms_.end()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            editRooms([&] { rooms_.erase(room); });
            for (auto &[user, current] : currentRooms_)
                if (current == name) current = "home";
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.moveUser", Permission::Any, [this, &protocol, &permissions, roomName](const CommandContext &ctx, const Json &p) {
            const auto &name = roomName(p, 2);
            if (!p.contains("targetUserId") || !p["targetUserId"].is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected targetUserId");
            const auto &user = p["targetUserId"].get_ref<const UserId &>();
            if (!permissions.hasPermissions(*ctx.userId, user == *ctx.userId ? Permission::NavigateRooms : Permission::MoveParticipants))
                throw ProtocolError(ProtocolErrorCode::Forbidden, "Room movement not permitted");
            if (std::ranges::find(rooms_, name, &Room::name) == rooms_.end())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown room");
            try { static_cast<void>(permissions.getPermissions(user)); }
            catch (const std::invalid_argument &) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown user"); }
            currentRooms_.insert_or_assign(user, name);
            protocol.publishRoomLists();
            return p;
        });
        protocol.add_command("rooms.expand", Permission::ManageRooms, [this, &protocol](const CommandContext &, const Json &p) {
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
