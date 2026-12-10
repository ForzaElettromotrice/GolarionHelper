#include "golarion/play/room_manager.hpp"
#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"
#include "golarion/play/server_protocol.hpp"
#include "golarion/play/user_token.hpp"
#include "image_fixtures.hpp"
#include <fstream>

namespace fs = std::filesystem;
using namespace golarion::play;
using Json = nlohmann::json;

int main()
{
    struct Archive {
        fs::path path = fs::temp_directory_path() / ("rooms-" + UserToken::generate().value());
        ~Archive() { std::error_code ignored; fs::remove_all(path, ignored); }
    } archive;
    fs::create_directory(archive.path);
    ResourceManager resources;
    PermissionManager permissions(resources, "host");
    CampaignLibrary library(resources, archive.path);
    const auto asset = library.importImage("host", "Map", {}, test::pixelPng);
    const auto file = archive.path / "rooms.json";
    std::string first, second;
    {
        ServerProtocol protocol(resources);
        RoomManager rooms(archive.path, library);
        rooms.registerCommands(protocol, permissions, library);
        const auto send = [&](const char *name, Json args) {
            args["room"] = "Crypt";
            return protocol.dispatch(name, CommandContext{"host"}, args);
        };
        send("rooms.create", {{"width", 8}, {"height", 6}});
        send("rooms.expand", {{"side", "left"}, {"count", 2}});
        const auto place = [&] { return send("rooms.placeImage", {{"id", asset}, {"x", 1}, {"y", 1}, {"width", 2}, {"height", 1}}).at("placementId").get<std::string>(); };
        first = place();
        const auto middle = place();
        send("rooms.setImageLayer", {{"placementId", middle}, {"layer", 1}});
        second = place();
        send("rooms.deleteImage", {{"placementId", place()}});
        send("rooms.moveImage", {{"placementId", first}, {"x", -1.25}, {"y", 2.5}});
        send("rooms.resizeImage", {{"placementId", first}, {"width", 3.75}, {"height", 1.5}});
        send("rooms.rotateImage", {{"placementId", first}, {"angle", 22.5}});
        send("rooms.flipImage", {{"placementId", first}});
        send("rooms.reorderImage", {{"placementId", first}, {"direction", "forward"}});
        send("rooms.reorderImage", {{"placementId", first}, {"direction", "forward"}}); // Already in front.
        try { send("rooms.reorderImage", {{"placementId", first}, {"direction", "sideways"}}); return 1; }
        catch (const ProtocolError &) {}
        const auto &stack = rooms.rooms().at(1).images;
        if (stack.size() != 3 || stack[0].placementId != second || stack[1].placementId != middle ||
            stack[1].layer != RoomLayer::Master || stack[2].placementId != first) return 1;
        send("rooms.setImageLayer", {{"placementId", first}, {"layer", 2}});
        send("rooms.deleteImage", {{"placementId", middle}});
        fs::rename(file, archive.path / "backup");
        fs::create_directory(file);
        bool rejected = false;
        try { send("rooms.deleteImage", {{"placementId", first}}); }
        catch (const std::exception &) { rejected = true; }
        if (!rejected || rooms.rooms().at(1).images.size() != 2) return 1;
        fs::remove(file);
        fs::rename(archive.path / "backup", file);
    }
    {
        RoomManager reopened(archive.path, library);
        if (reopened.rooms().size() != 2 || reopened.rooms()[0].name != "home") return 1;
        const auto &room = reopened.rooms()[1];
        if (room.name != "Crypt" || room.left != -2 || room.right != 7 || room.bottom != 5 || room.images.size() != 2) return 1;
        const auto &b = room.images[0], &a = room.images[1];
        if (a.layer != RoomLayer::Players || b.layer != RoomLayer::Map || a.placementId != first || b.placementId != second || a.imageId != asset || b.imageId != asset ||
            a.x != -1.25 || a.y != 2.5 || a.width != 3.75 || a.height != 1.5 || a.angle != 337.5 || !a.flipped ||
            b.x != 1 || b.y != 1 || b.angle != 0 || b.flipped) return 1;
    }
    // Simulate interruption between the library and room archive writes.
    library.removeEntry(asset);
    if (!RoomManager(archive.path, library).rooms().at(1).images.empty()) return 1;
    std::ofstream(file) << "{";
    try { RoomManager invalid(archive.path, library); }
    catch (const Json::parse_error &) { return 0; }
    return 1;
}
