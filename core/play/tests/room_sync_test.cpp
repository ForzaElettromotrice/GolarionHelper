#include "host_client.hpp"
#include "image_fixtures.hpp"
#include <fstream>
#include "client_wire.hpp"
#include "golarion/play/session_server.hpp"

#include <chrono>
#include <filesystem>
#include <future>
#include <thread>

int main()
{
    using namespace golarion::play;
    using namespace std::chrono_literals;
    const Room geometry{"Test"};
    // Both world projections reach the room, but only empty bounding-box space intersects.
    if (geometry.overlapsImage(-3, -1.05, 4, 0.1, 135) ||
        !geometry.overlapsImage(-3, -1.05, 4, 0.1, 45)) return 1;
    ClientRoomManager replica;
    nlohmann::json row{{"name", "home"}, {"left", 0}, {"right", 15}, {"top", 0}, {"bottom", 8}};
    auto other = row;
    other["name"] = "Crypt";
    nlohmann::json list{{"currentRoom", "Crypt"}, {"rooms", {row, other}}, {"userRooms", {{"host", "Crypt"}}}};
    replica.applyList(list);
    auto previous = replica.toView();
    if (previous->currentRoom().name != "Crypt") return 1;
    list["rooms"] = nlohmann::json::array({row});
    try { replica.applyList(list); return 1; } catch (const ProtocolError &) {}
    if (replica.toView() != previous) return 1;
    list["currentRoom"] = "home";
    list.erase("userRooms");
    replica.applyList(list);
    if (replica.toView()->userRooms || previous->userRooms->at("host") != "Crypt") return 1;
    if (replica.toView()->rooms.size() != 1 || previous->rooms.size() != 2) return 1;

    struct IdentityArchive {
        std::filesystem::path path = std::filesystem::temp_directory_path() / ("rooms-test-" + UserToken::generate().value() + ".json");
        ~IdentityArchive() { std::error_code error; std::filesystem::remove_all(path, error); }
    } archive;
    SessionServer server("host", {}, archive.path);
    const auto port = server.startHosting("127.0.0.1", 0);
    std::promise<int> first, second;
    SessionClient client;
    const auto subscription = client.subscribe([&, count = 0](SessionEvent event) mutable {
        if (event != SessionEvent::RoomsUpdated) return;
        const auto view = client.toView<SessionSection::Rooms>();
        if (count < 2) (count++ == 0 ? first : second).set_value(view && view->currentRoom().name == "home" ? view->currentRoom().left : 1);
    });
    auto initial = first.get_future(), expanded = second.get_future();
    test::connectHost(client, server, port);
    if (initial.wait_for(5s) != std::future_status::ready || initial.get() != 0) return 1;
    client.expandRoom("home", RoomSide::Left, 2).get();
    if (expanded.wait_for(5s) != std::future_status::ready || expanded.get() != -2) return 1;
    client.unsubscribe(subscription);
    SessionClient player;
    const auto joined = player.joinSession("127.0.0.1", port, SessionCode(server.getSessionCode())).get();
    using Positions = std::map<UserId, std::string>;
    const Positions bothHome{{"host", "home"}, {joined.userId, "home"}};
    const Positions split{{"host", "home"}, {joined.userId, "Crypt"}};
    const Positions bothCrypt{{"host", "Crypt"}, {joined.userId, "Crypt"}};
    const auto sees = [](SessionClient &peer, std::size_t count, std::string_view current, const std::optional<Positions> &expected = std::nullopt) {
        const auto deadline = std::chrono::steady_clock::now() + 3s;
        do {
            const auto rooms = peer.toView<SessionSection::Rooms>();
            if (rooms && rooms->rooms.size() == count && rooms->currentRoom().name == current
                && rooms->userRooms == expected) return true;
            std::this_thread::sleep_for(5ms);
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    };
    const nlohmann::json crypt{{"room", "Crypt"}}, move{{"room", "Crypt"}, {"targetUserId", joined.userId}};
    client.createRoom("Crypt").get();
    if (!sees(client, 2, "home", bothHome) || !sees(player, 1, "home")) return 1;
    RoomAnnotation stroke{AnnotationKind::Stroke,RoomLayer::Players,"#10aa33",{{0.25,1.0},{1.5,2.0}}, {}, {}};
    RoomAnnotation text{AnnotationKind::Text,RoomLayer::Master,"#222222",{{2,2}}, "Segreto", {}};
    const auto hiddenText = client.addRoomAnnotation("home",text).get().at("id").get<std::string>();
    try { player.transformRoomText("home",hiddenText,{1,2},1).get(); return 1; } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
    const auto strokeId = player.addRoomAnnotation("home",stroke).get().at("id").get<std::string>();
    player.transformRoomStroke("home",strokeId,{2,1},0.13).get();
    const auto waitAnnotations = [](SessionClient &peer, std::size_t count) {
        const auto limit = std::chrono::steady_clock::now() + 3s;
        do {
            const auto rooms = peer.toView<SessionSection::Rooms>();
            if (rooms && rooms->currentRoom().annotations.size() == count) return true;
            std::this_thread::sleep_for(5ms);
        } while (std::chrono::steady_clock::now() < limit);
        return false;
    };
    if (!waitAnnotations(client,2) || !waitAnnotations(player,1) || player.toView<SessionSection::Rooms>()->currentRoom().annotations.front().color != "#10aa33") return 1;
    try { player.addRoomAnnotation("home",text).get(); return 1; } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
    text.layer = RoomLayer::Players;
    client.updatePermissions(joined.userId, {}, Permission::DrawRoom).get();
    try { player.transformRoomStroke("home",strokeId,{1,1},0.065).get(); return 1; } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
    try { player.addRoomAnnotation("home",stroke).get(); return 1; } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
    const auto label = player.addRoomAnnotation("home",text).get().at("id").get<std::string>();
    player.transformRoomText("home",label,{3.25,2},1.5).get();
    const auto limit = std::chrono::steady_clock::now() + 3s;
    for (;;) {
        const auto view = client.toView<SessionSection::Rooms>();
        const auto &last = view->currentRoom().annotations.back();
        if (last.id == label && last.points.front().x == 3.25 && last.textSize == 1.5) break;
        if (std::chrono::steady_clock::now() >= limit) return 1;
        std::this_thread::sleep_for(5ms);
    }
    client.updatePermissions(joined.userId, Permission::DrawRoom, Permission::AddRoomText).get();
    try { player.addRoomAnnotation("home",text).get(); return 1; } catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
    player.addRoomAnnotation("home",stroke).get();
    const auto imageFile = archive.path / "private.png";
    { std::ofstream file(imageFile, std::ios::binary); file.write(reinterpret_cast<const char *>(test::pixelPng), sizeof(test::pixelPng)); file << std::string(200000, 'x'); }
    const auto image = client.importImage(imageFile).get().at("id").get<std::string>();
    try { player.placeRoomImage("home", image, 0, 0, 1, 1).get(); return 1; } catch (const ProtocolError &) {}
    try { client.placeRoomImage("home", image, -3, 0, 1, 1).get(); return 1; } catch (const ProtocolError &) {}
    try { client.placeRoomImage("home", image, 0, 0, 0, 1).get(); return 1; } catch (const ProtocolError &) {}
    try { client.placeRoomImage("home", image, 0, 0, 1, -1).get(); return 1; } catch (const ProtocolError &) {}
    const auto hidden = client.placeRoomImage("home", image, 0, 0, 1, 1, RoomLayer::Master).get().at("placementId").get<std::string>();
    const auto visible = client.placeRoomImage("home", image, 0, 0, 1, 1, RoomLayer::Players).get().at("placementId").get<std::string>();
    const auto waitLayer = [&](SessionClient &peer, std::size_t count, RoomLayer layer) {
        const auto deadline = std::chrono::steady_clock::now() + 3s;
        do {
            const auto rooms = peer.toView<SessionSection::Rooms>();
            if (rooms && rooms->currentRoom().images.size() == count &&
                (!count || rooms->currentRoom().images.front().layer == layer)) return true;
            std::this_thread::sleep_for(5ms);
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    };
    if (!waitLayer(client, 2, RoomLayer::Master) || !waitLayer(player, 1, RoomLayer::Players)) return 1;
    client.applyPermissionPreset(joined.userId, PermissionPreset::Spectator).get();
    if (!waitLayer(player, 2, RoomLayer::Master)) return 1;
    try { player.moveRoomImage("home", visible, 2, 2).get(); return 1; } catch (const ProtocolError &) {}
    try { player.moveUserToRoom(joined.userId, "Crypt").get(); return 1; } catch (const ProtocolError &) {}
    client.updatePermissions(joined.userId, Permission::MovePlayerPieces, {}).get();
    player.moveRoomImage("home", visible, 2, 2).get();
    client.applyPermissionPreset(joined.userId, PermissionPreset::Player).get();
    try { player.setRoomImageLayer("home", visible, RoomLayer::Master).get(); return 1; } catch (const ProtocolError &) {}
    client.setRoomImageLayer("home", visible, RoomLayer::Master).get();
    if (!waitLayer(player, 0, RoomLayer::Map)) return 1;
    client.updatePermissions(joined.userId, (Permission::ObserveRooms | Permission::ViewMasterLayer), {}).get();
    if (!waitLayer(player, 2, RoomLayer::Master)) return 1;
    client.updatePermissions(joined.userId, {}, (Permission::ObserveRooms | Permission::ViewMasterLayer)).get();
    if (!waitLayer(player, 0, RoomLayer::Map)) return 1;
    client.deleteRoomImage("home", visible).get();
    client.deleteRoomImage("home", hidden).get();
    std::promise<std::shared_ptr<const SessionRoomList>> completion;
    auto ready = completion.get_future();
    const auto observer = player.subscribe([&, delivered = false](SessionEvent event) mutable {
        if (event != SessionEvent::RoomsUpdated || delivered) return;
        auto view = player.toView<SessionSection::Rooms>();
        if (view && view->imageFiles.contains(image)) {
            delivered = true;
            completion.set_value(std::move(view));
        }
    });
    const auto firstPlacement = client.placeRoomImage("home", image, -2.75, -0.75, 1, 1).get().at("placementId").get<std::string>();
    if (ready.wait_for(5s) != std::future_status::ready) return 1;
    auto displayed = ready.get();
    player.unsubscribe(observer);
    const auto cached = *displayed->imageFiles.at(image);
    const auto contents = [](const auto &path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    if (contents(cached) != contents(imageFile)) return 1;
    const auto secondPlacement = client.placeRoomImage("home", image, 1, 1, 1, 1).get().at("placementId").get<std::string>();
    if (firstPlacement == secondPlacement) return 1;
    try { player.moveRoomImage("home", firstPlacement, 2, 2).get(); return 1; } catch (const ProtocolError &) {}
    try { player.deleteRoomImage("home", firstPlacement).get(); return 1; } catch (const ProtocolError &) {}
    try { client.moveRoomImage("home", firstPlacement, -3, 0).get(); return 1; } catch (const ProtocolError &) {}
    try { player.resizeRoomImage("home", firstPlacement, 2, 2).get(); return 1; } catch (const ProtocolError &) {}
    try { client.resizeRoomImage("home", firstPlacement, 0.5, 1).get(); return 1; } catch (const ProtocolError &) {}
    client.resizeRoomImage("home", firstPlacement, 2.5, 1.25).get();
    client.moveRoomImage("home", firstPlacement, -2.9375, 2.25).get();
    try { player.rotateRoomImage("home", firstPlacement, 45).get(); return 1; } catch (const ProtocolError &) {}
    try { player.reorderRoomImage("home", firstPlacement, LayerStep::Forward).get(); return 1; } catch (const ProtocolError &) {}
    try { player.flipRoomImage("home", firstPlacement).get(); return 1; } catch (const ProtocolError &) {}
    client.rotateRoomImage("home", firstPlacement, -387.25).get();
    client.flipRoomImage("home", firstPlacement).get();
    const auto waitImages = [&](bool deleted) {
        const auto until = std::chrono::steady_clock::now() + 3s;
        do {
            const auto view = player.toView<SessionSection::Rooms>();
            const auto &images = view->currentRoom().images;
            if (images.size() == (deleted ? 1u : 2u) && images.back().placementId == secondPlacement &&
                images.back().x == 1 && images.back().y == 1 && images.back().angle == 0 && !images.back().flipped && view->imageFiles.contains(image) &&
                (deleted || (images.front().placementId == firstPlacement && images.front().x == -2.9375 && images.front().y == 2.25 && images.front().width == 2.5 && images.front().height == 1.25 && images.front().angle == 27.25 && images.front().flipped))) return true;
            std::this_thread::sleep_for(5ms);
        } while (std::chrono::steady_clock::now() < until);
        return false;
    };
    if (!waitImages(false)) return 1;
    const auto edge = client.placeRoomImage("home", image, -5.75, 4, 4, 0.5).get().at("placementId").get<std::string>();
    try { client.rotateRoomImage("home", edge, 90).get(); return 1; } catch (const ProtocolError &) {}
    client.deleteRoomImage("home", edge).get();
    client.deleteRoomImage("home", firstPlacement).get();
    if (!waitImages(true)) return 1;
    try { client.deleteRoomImage("home", firstPlacement).get(); return 1; } catch (const ProtocolError &) {}
    client.moveUserToRoom(joined.userId, "Crypt").get();
    client.deleteLibraryEntry(image).get();
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!client.toView<SessionSection::Rooms>()->currentRoom().images.empty()) {
        if (std::chrono::steady_clock::now() >= deadline) return 1;
        std::this_thread::sleep_for(5ms);
    }
    if (!sees(player, 1, "Crypt") || !sees(client, 2, "home", split)) return 1;
    if (!player.toView<SessionSection::Rooms>()->imageFiles.empty() || !std::filesystem::exists(cached)) return 1;
    displayed.reset();
    if (std::filesystem::exists(cached)) return 1;
    client.moveUserToRoom("host", "Crypt").get();
    if (!sees(client, 2, "Crypt", bothCrypt)) return 1;
    client.updatePermissions(joined.userId, (Permission::ObserveRooms | Permission::ViewMasterLayer), {}).get();
    if (!sees(player, 2, "Crypt", bothCrypt)) return 1;
    client.updatePermissions(joined.userId, {}, (Permission::ObserveRooms | Permission::ViewMasterLayer)).get();
    if (!sees(player, 1, "Crypt")) return 1;
    client.moveUserToRoom("host", "home").get();
    SessionClient companion;
    const auto third = companion.joinSession("127.0.0.1", port, SessionCode(server.getSessionCode())).get();
    Positions three = split;
    three.emplace(third.userId, "home");
    if (!sees(client, 2, "home", three)) return 1;
    if (player.toView<SessionSection::Rooms>()->currentRoom().right != 15 ||
        player.toView<SessionSection::Rooms>()->currentRoom().bottom != 8) return 1;
    client.deleteRoom("Crypt").get();
    three.at(joined.userId) = "home";
    if (!sees(player, 1, "home") || !sees(client, 1, "home", three)) return 1;
    companion.disconnectFromHost();
    if (!sees(player, 1, "home") || !sees(client, 1, "home", bothHome)) return 1;
    player.disconnectFromHost();
    if (!sees(client, 1, "home", Positions{{"host", "home"}})) return 1;
    player.resumeSession("127.0.0.1", port, SessionCode(server.getSessionCode()), *joined.userToken).get();
    if (!sees(client, 1, "home", bothHome)) return 1;
    client.createRoom("Crypt", 1920, 1080).get();
    client.moveUserToRoom(joined.userId, "Crypt").get();
    if (!sees(player, 1, "Crypt")) return 1;
    const auto sized = player.toView<SessionSection::Rooms>()->currentRoom();
    if (sized.left != 0 || sized.right != 1919 || sized.top != 0 || sized.bottom != 1079) return 1;
    const auto secretAsset = client.importImage(imageFile).get().at("id").get<std::string>();
    const auto secret = client.placeRoomImage("home", secretAsset, 1, 1, 1, 1, RoomLayer::Master).get().at("placementId").get<std::string>();
    client.disconnectFromHost();
    if (client.toView<SessionSection::Rooms>()) return 1;
    player.disconnectFromHost();
    ResourceManager hostResources, playerResources;
    ClientProtocol rawHost(hostResources), rawPlayer(playerResources);
    test::connectHost(rawHost, server, port);
    rawPlayer.resumeSession("127.0.0.1", port, SessionCode(server.getSessionCode()), *joined.userToken).get();
    ClientWire::request(rawHost, "rooms.delete", crypt).get();
    const auto rejected = [](ClientProtocol &caller, const char *command, nlohmann::json payload, ProtocolErrorCode code) {
        try { ClientWire::request(caller, command, std::move(payload)).get(); }
        catch (const ProtocolError &e) { return e.code() == code; }
        return false;
    };
    const auto forbidden = ProtocolErrorCode::Forbidden, invalid = ProtocolErrorCode::InvalidRequest;
    const nlohmann::json chunk{{"room", "home"}, {"id", secretAsset}, {"offset", 0u}};
    if (!rejected(rawPlayer, "rooms.imageChunk", chunk, forbidden)) return 1;
    if (!rejected(rawHost, "rooms.setImageLayer", {{"room", "home"}, {"placementId", secret}, {"layer", 3}}, invalid)) return 1;
    ClientWire::request(rawHost, "rooms.setImageLayer", {{"room", "home"}, {"placementId", secret}, {"layer", 2}}).get();
    if (ClientWire::request(rawPlayer, "rooms.imageChunk", chunk).get().at("data").empty()) return 1;
    if (!rejected(rawPlayer, "rooms.create", crypt, forbidden) || !rejected(rawPlayer, "rooms.delete", crypt, forbidden)
        || !rejected(rawPlayer, "rooms.moveUser", move, forbidden)) return 1;
    if (!rejected(rawHost, "rooms.delete", {{"room", "home"}}, invalid)
        || !rejected(rawHost, "rooms.create", {{"room", " "}}, invalid)
        || !rejected(rawHost, "rooms.moveUser", move, invalid)) return 1;
    for (const auto &bad : {nlohmann::json{{"width", 2}}, nlohmann::json{{"width", 0}, {"height", 2}},
                            nlohmann::json{{"width", 2}, {"height", 1.5}}, nlohmann::json{{"width", 4294967296ULL}, {"height", 1}}})
    {
        auto payload = crypt;
        payload.update(bad);
        if (!rejected(rawHost, "rooms.create", payload, invalid)) return 1;
    }
    if (!rejected(rawHost, "rooms.delete", crypt, invalid)) return 1;
    ClientWire::request(rawHost, "rooms.create", crypt).get();
    if (!rejected(rawHost, "rooms.create", crypt, invalid)
        || !rejected(rawHost, "rooms.moveUser", {{"room", "Crypt"}, {"targetUserId", "unknown"}}, invalid)) return 1;
    return 0;
}
