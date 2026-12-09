#include "host_client.hpp"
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
    client.moveUserToRoom(joined.userId, "Crypt").get();
    if (!sees(player, 1, "Crypt") || !sees(client, 2, "home", split)) return 1;
    client.moveUserToRoom("host", "Crypt").get();
    if (!sees(client, 2, "Crypt", bothCrypt)) return 1;
    client.updatePermissions(joined.userId, Permission::RoomManager, {}).get();
    if (!sees(player, 2, "Crypt", bothCrypt)) return 1;
    client.updatePermissions(joined.userId, {}, Permission::RoomManager).get();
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
