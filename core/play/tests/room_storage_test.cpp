#include "golarion/play/room_manager.hpp"
#include "golarion/play/sheet_manager.hpp"
#include "golarion/character/character_sheet.hpp"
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
        SheetManager sheets(library);
        rooms.registerCommands(protocol, permissions, library, &sheets);
        library.addEntry("hero", LibraryEntryKind::Sheet, "Hero");
        golarion::CharacterSheet hero;
        hero.setPortrait({golarion::CharacterImageFormat::Png, {99}});
        hero.setToken({golarion::CharacterImageFormat::Png, {1, 2, 3}});
        hero.save(library.sheetPath("hero"));
        protocol.dispatch("rooms.placeImage", CommandContext{"host"},
            {{"room", "home"}, {"id", "hero"}, {"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}});
        const auto tokenChunk = protocol.dispatch("rooms.imageChunk", CommandContext{"host"},
            {{"room", "home"}, {"id", sheets.tokenMediaId("hero")}, {"offset", 0u}});
        if (tokenChunk.at("data") != "010203") return 1;
        const auto tokenId = rooms.rooms()[0].images[0].placementId;
        const Json options{{"linked",false},{"name","Guardia"},{"showName",false}};
        for (const auto &[action, value] : options.items()) {
            protocol.dispatch("rooms.updateToken", CommandContext{"host"}, {{"room","home"},{"placementId",tokenId},{"action",action},{"value",value}});
        }
        library.addEntry("empty", LibraryEntryKind::Sheet, "Empty");
        golarion::CharacterSheet{}.save(library.sheetPath("empty"));
        try {
            protocol.dispatch("rooms.placeImage", CommandContext{"host"},
                {{"room", "home"}, {"id", "empty"}, {"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}});
            return 1;
        } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::SheetTokenMissing) return 1; }
        const auto send = [&](const char *name, Json args) {
            args["room"] = "Crypt";
            return protocol.dispatch(name, CommandContext{"host"}, args);
        };
        send("rooms.create", {{"width", 8}, {"height", 6}});
        const Json stroke{{"kind","stroke"},{"layer",0},{"points",{{1.25,2.0},{2.5,3.0}}},{"color","#00ccff"},{"text",""},{"id",""}};
        const auto strokeId = send("rooms.draw", {{"annotation",stroke}}).at("id");
        send("rooms.transformStroke", {{"id",strokeId},{"x",2},{"y",1},{"width",0.13}});
        const auto label = send("rooms.addText", {{"annotation",{{"kind","text"},{"layer",1},{"points",{{1,1}}},{"color","#111111"},{"text","Porta"},{"id",""}}}}).at("id");
        send("rooms.transformText", {{"id",label},{"x",-0.25},{"y",-0.25},{"size",0.9}});
        try { send("rooms.transformText", {{"id",label},{"x",-20},{"y",1},{"size",0.9}}); return 1; }
        catch (const std::exception &) {}
        auto crossing = stroke;
        crossing["points"] = {{-3,1},{9,1}};
        send("rooms.draw", {{"annotation",crossing}});
        crossing["points"] = {{-3,1},{-3,-2},{9,-2}};
        try { send("rooms.draw", {{"annotation",crossing}}); return 1; }
        catch (const std::exception &) {}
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
        if (reopened.rooms()[0].images.size() != 1 || reopened.rooms()[0].images[0].imageId != "hero") return 1;
        const auto &token = reopened.rooms()[0].images[0].token;
        if (!token || token->linked || !token->health || token->name != "Guardia" || token->showName) return 1;
        const auto &room = reopened.rooms()[1];
        if (room.annotations.size() != 3 || room.annotations[2].points.front().x != -3 || room.annotations[0].points.back().x != 4.5 || room.annotations[0].points.back().y != 3 ||
            room.annotations[0].strokeWidth != 0.13 || room.annotations[0].color != "#00ccff" ||
            room.annotations[1].text != "Porta" || room.annotations[1].layer != RoomLayer::Master || room.annotations[1].id.empty() ||
            room.annotations[1].points.front().x != -0.25 || room.annotations[1].textSize != 0.9) return 1;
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
