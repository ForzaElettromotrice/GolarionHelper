#include "host_client.hpp"
#include "golarion/play/sheet_manager.hpp"
#include "golarion/play/session_server.hpp"

#include <chrono>
#include <atomic>
#include <future>
#include <thread>
#include <fstream>
#include <stdexcept>

namespace
{
    golarion::play::SessionSheetList awaitList(const golarion::play::SessionClient &client, std::size_t sheets, std::size_t folders)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        do
        {
            const auto list = client.toView<golarion::play::SessionSection::Sheets>();
            if (list && list->sheets.size() == sheets && list->folders.size() == folders) return *list;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        throw std::runtime_error("Timed out waiting for sheet list event");
    }
}

int main()
{
    namespace fs = std::filesystem;
    using namespace golarion::play;
    const auto root = fs::temp_directory_path() / ("golarion-sheet-index-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
    const auto folder = root / "sheets";
    if (!SheetManager(root).namesById().empty() || fs::exists(folder)) return 1;
    fs::create_directory(folder);
    const auto index = folder / "index.json";
    std::ofstream(index) << R"([{"id":"a","name":"Mago"},{"id":"b","name":"Mago"}])";
    std::ofstream(folder / "a.json") << "not a valid sheet";
    const SheetManager manager(root);
    if (manager.namesById().size() != 2 || manager.namesById().at("a") != "Mago" || manager.namesById().at("b") != "Mago") return 1;
    for (const char *invalid : {"{", "{}", R"([{"id":"a"}])", R"([{"id":"a","name":" "}])",
                               R"([{"id":"a","name":"Uno"},{"id":"a","name":"Due"}])",
                               R"({"sheets":[],"folders":[{"id":"a","name":"A","parentId":"b"},{"id":"b","name":"B","parentId":"a"}]})",
                               R"({"sheets":[{"id":"a","name":"A","folderId":"missing"}],"folders":[]})",
                               R"({"sheets":[{"id":"a","name":"A"}],"folders":[{"id":"a","name":"B"}]})"})
    {
        std::ofstream(index) << invalid;
        try { SessionServer host("host", std::nullopt, root); }
        catch (const std::exception &) { continue; }
        return 1;
    }
    fs::remove(index);
    using Json = nlohmann::json;
    std::string id;
    {
        SessionServer host("host", std::nullopt, root);
        std::promise<void> entered, readerDone;
        auto reading = readerDone.get_future();
        std::promise<bool> completed;
        std::atomic<int> firstCalls = 0, deliveries = 0;
        SessionClient::SubscriptionId once{};
        SessionClient local;
        const auto throwing = local.subscribe([](SessionEvent) { throw std::runtime_error("observer failure"); });
        once = local.subscribe([&](SessionEvent event) {
            ++firstCalls;
            const auto list = local.toView<SessionSection::Sheets>();
            const bool removed = local.unsubscribe(once);
            entered.set_value();
            // A different thread must be able to read while this observer is still running.
            const bool unlocked = reading.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
            completed.set_value(unlocked && removed && event == SessionEvent::SheetListUpdated && list && list->sheets.empty());
        });
        const auto persistent = local.subscribe([&](SessionEvent) { ++deliveries; });
        if (local.toView<SessionSection::Sheets>()) return 1;
        test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        if (entered.get_future().wait_for(std::chrono::seconds(5)) != std::future_status::ready) return 1;
        const auto initial = local.toView<SessionSection::Sheets>();
        readerDone.set_value();
        if (!completed.get_future().get() || !initial || !initial->folders.empty()) return 1;
        auto call = [&](const char *name, Json payload) { return local.sendCommand(name, std::move(payload)).get(); };
        for (const auto &payload : {Json{{"name", "  "}}, Json{{"name", 2}}, Json{{"name", "A"}, {"id", "external"}}})
        {
            try { call("sheets.create", payload); }
            catch (const ProtocolError &e) { if (e.code() == ProtocolErrorCode::InvalidRequest) continue; }
            return 1;
        }
        id = call("sheets.create", {{"name", " Mago "}}).at("id").get<std::string>();
        const auto other = call("sheets.create", {{"name", "Mago"}}).at("id").get<std::string>();
        if (id == other || SheetManager(root).namesById().size() != 2) return 1;
        const auto sheet = Json::parse(std::ifstream(folder / ("sheet-" + id + ".json")));
        if (sheet.at("identity").at("name") != "Mago") return 1;
        if (call("sheets.delete", {{"id", other}}).at("id") != other || fs::exists(folder / ("sheet-" + other + ".json"))) return 1;
        if (!local.unsubscribe(throwing)) return 1;
        if (!host.sendEvent("host", "sheets.list", Json::object())) return 1;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (local.toView<SessionSection::Connection>().state != ClientConnectionState::Disconnected)
        {
            if (std::chrono::steady_clock::now() >= deadline) return 1;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        if (firstCalls != 1 || deliveries != 4 || !local.unsubscribe(persistent)) return 1;
    }
    {
        SessionServer host("host", std::nullopt, root);
        SessionClient local;
        test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        if (SheetManager(root).namesById().at(id) != "Mago") return 1;
        fs::rename(index, folder / "backup.json");
        fs::create_directory(index); // Block the atomic index replacement.
        try { local.sendCommand("sheets.list", Json::object()).get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::UnknownCommand) return 1; }
        const auto typedRoot = awaitList(local, 1, 0);
        if (!typedRoot.folders.empty() || typedRoot.sheets.size() != 1 || typedRoot.sheets.front().folderId
            || typedRoot.sheets.front().id != id || typedRoot.sheets.front().name != "Mago") return 1;
        try { local.sendCommand("sheets.delete", {{"id", id}}).get(); return 1; } catch (const std::exception &) {}
        if (!fs::is_regular_file(folder / ("sheet-" + id + ".json"))) return 1;
        fs::remove(index);
        fs::rename(folder / "backup.json", index);
        local.sendCommand("sheets.delete", {{"id", id}}).get();
        try { local.sendCommand("sheets.delete", {{"id", "../index"}}).get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return 1; }
        if (!SheetManager(root).namesById().empty() || fs::exists(folder / ("sheet-" + id + ".json"))) return 1;
    }
    std::string parent, child, sheet;
    {
        SessionServer host("host", std::nullopt, root);
        SessionClient local;
        test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        auto call = [&](const char *name, Json payload) { return local.sendCommand(name, std::move(payload)).get(); };
        parent = call("sheets.folders.create", {{"name", "PNG"}}).at("id");
        child = call("sheets.folders.create", {{"name", "Alleati"}, {"parentId", parent}}).at("id");
        sheet = call("sheets.create", {{"name", "Merisiel"}, {"folderId", child}}).at("id");
        host.saveIdentityState(root / "identities.json");
        SessionClient player;
        const auto admission = player.joinSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode())).get();
        auto hidden = awaitList(player, 0, 0);
        if (!hidden.folders.empty() || !hidden.sheets.empty()) return 1;
        call("sheets.setAccess", {{"id", sheet}, {"userId", admission.userId}, {"access", "read"}});
        const auto visible = awaitList(player, 1, 2);
        if (visible.sheets.size() != 1 || visible.sheets.front().id != sheet || visible.sheets.front().folderId != child
            || visible.folders.size() != 2) return 1;
        for (const auto &entry : visible.folders)
        {
            if (entry.id == parent && entry.name == "PNG" && !entry.parentId) continue;
            if (entry.id == child && entry.name == "Alleati" && entry.parentId == parent) continue;
            return 1;
        }
        const auto unchanged = player.toView().sheetList;
        if (player.toView<SessionSection::Sheets>() != unchanged) return 1;
        const auto unrelated = call("sheets.folders.create", {{"name", "Privata"}}).at("id");
        awaitList(local, 1, 3);
        player.sendCommand("session.getParticipants", Json::object()).get();
        if (player.toView<SessionSection::Sheets>() != unchanged) return 1;
        call("permissions.applyPreset", {{"targetUserId", admission.userId}, {"preset", "master"}});
        awaitList(player, 1, 3);
        call("permissions.applyPreset", {{"targetUserId", admission.userId}, {"preset", "player"}});
        awaitList(player, 1, 2);
        call("sheets.setAccess", {{"id", sheet}, {"userId", admission.userId}, {"access", nullptr}});
        awaitList(player, 0, 0);
        player.disconnectFromHost();
        if (player.toView<SessionSection::Sheets>()) return 1;
        call("sheets.setAccess", {{"id", sheet}, {"userId", admission.userId}, {"access", "read"}});
        player.resumeSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode()), *admission.userToken).get();
        awaitList(player, 1, 2);
        call("sheets.folders.delete", {{"id", unrelated}});
        const auto file = folder / ("sheet-" + sheet + ".json");
        const auto before = Json::parse(std::ifstream(file));
        auto rejects = [&](const char *name, Json payload) {
            try { call(name, std::move(payload)); }
            catch (const ProtocolError &e) { return e.code() == ProtocolErrorCode::InvalidRequest; }
            return false;
        };
        if (!rejects("sheets.folders.delete", {{"id", sheet}})
            || !rejects("sheets.move", {{"id", parent}, {"folderId", child}}) || !rejects("sheets.move", {{"id", child}, {"folderId", child}})
            || !rejects("sheets.move", {{"id", child}, {"folderId", sheet}}) || !rejects("sheets.move", {{"id", sheet}})
            || !rejects("sheets.create", {{"name", "A"}, {"folderId", sheet}}) || !rejects("sheets.delete", {{"id", parent}})) return 1;
        call("sheets.move", {{"id", child}, {"folderId", nullptr}});
        call("sheets.move", {{"id", parent}, {"folderId", child}});
        call("sheets.move", {{"id", sheet}, {"folderId", parent}});
        if (Json::parse(std::ifstream(file)) != before) return 1;
    }
    {
        SessionServer host("host", std::nullopt, root);
        SessionClient local;
        test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        auto call = [&](const char *name, Json payload) { return local.sendCommand(name, std::move(payload)).get(); };
        const std::string direct = call("sheets.create", {{"name", "Diretta"}, {"folderId", child}}).at("id");
        const std::string sibling = call("sheets.folders.create", {{"name", "Giocatori"}}).at("id");
        const std::string keep = call("sheets.create", {{"name", "Merisiel"}, {"folderId", sibling}}).at("id");
        auto sheetFile = [&](const std::string &entry) { return folder / ("sheet-" + entry + ".json"); };
        fs::rename(index, folder / "backup.json");
        fs::create_directory(index);
        try { call("sheets.folders.delete", {{"id", child}}); return 1; } catch (const std::exception &) {}
        if (!fs::is_regular_file(sheetFile(sheet)) || !fs::is_regular_file(sheetFile(direct))) return 1;
        fs::remove(index);
        fs::rename(folder / "backup.json", index);
        if (call("sheets.folders.delete", {{"id", child}}) != Json{{"id", child}}) return 1;
        if (fs::exists(sheetFile(sheet)) || fs::exists(sheetFile(direct)) || !fs::is_regular_file(sheetFile(keep))) return 1;
        const SheetManager reopened(root);
        if (reopened.namesById().size() != 1 || reopened.namesById().at(keep) != "Merisiel") return 1;
        const auto saved = Json::parse(std::ifstream(index));
        if (saved.at("folders").size() != 1 || saved.at("folders").at(0).at("id") != sibling) return 1;
    }
    {
        ResourceManager resources;
        ServerProtocol protocol(resources);
        PermissionManager permissions(resources, "host");
        SheetManager sheets({});
        sheets.registerCommands(protocol, permissions);
        const auto connection = protocol.registerConnection();
        for (const auto command : {"sheets.setAccess", "sheets.create", "sheets.delete", "sheets.move", "sheets.folders.create", "sheets.folders.delete"})
        {
            try { protocol.dispatch(command, protocol.makeContext(connection), Json::object()); return 1; }
            catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
        }
        permissions.registerUser("alice");
        protocol.bindUser(connection, "alice");
        const auto actor = protocol.makeContext(connection);
        auto mutationsForbidden = [&] {
            for (const auto command : {"sheets.setAccess", "sheets.create", "sheets.delete", "sheets.move", "sheets.folders.create", "sheets.folders.delete"})
            {
                try { protocol.dispatch(command, actor, Json::object()); return false; }
                catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return false; }
            }
            return true;
        };
        if (!mutationsForbidden()) return 1;
        for (const auto flag : {Permission::Permission1, Permission::Permission2, Permission::Permission3})
            permissions.updatePermissions("host", "alice", PermissionSet{}, flag);
        auto list = [&] { return sheets.visibleTree(*actor.userId, permissions); };
        const Json empty{{"folders", Json::array()}, {"sheets", Json::array()}};
        if (list() != empty) return 1;
        permissions.updatePermissions("host", "alice", Permission::ManageSheets, PermissionSet{});
        const auto bag = protocol.dispatch("sheets.folders.create", actor, Json{{"name", "Giocatori"}});
        const auto nested = protocol.dispatch("sheets.folders.create", actor, Json{{"name", "Vuota"}, {"parentId", bag.at("id")}});
        const auto created = protocol.dispatch("sheets.create", actor, Json{{"name", "Guerriero"}, {"folderId", bag.at("id")}});
        const auto snapshot = list();
        auto nestedEntry = nested;
        nestedEntry["parentId"] = bag.at("id");
        auto sheetEntry = created;
        sheetEntry["folderId"] = bag.at("id");
        const auto &folders = snapshot.at("folders");
        if (folders != Json::array({bag, nestedEntry}) && folders != Json::array({nestedEntry, bag})) return 1;
        if (snapshot.at("sheets") != Json::array({sheetEntry})) return 1;
        protocol.dispatch("sheets.folders.delete", actor, Json{{"id", bag.at("id")}});
        if (list() != empty) return 1;
        try { protocol.dispatch("sheets.delete", actor, Json{{"id", created.at("id")}}); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return 1; }
        if (!sheets.namesById().empty()) return 1;
        permissions.updatePermissions("host", "alice", PermissionSet{}, Permission::ManageSheets);
        if (!mutationsForbidden() || list() != empty) return 1;
    }
    {
        // An existing campaign without assignments starts private.
        const auto campaign = root / "sharing";
        const auto path = campaign / "sheets" / "index.json";
        fs::create_directories(path.parent_path());
        const Json group{{"id", "g"}, {"name", "Group"}};
        const Json team{{"id", "t"}, {"name", "Team"}, {"parentId", "g"}};
        const Json mage{{"id", "m"}, {"name", "Mage"}, {"folderId", "t"}};
        const Json empty{{"sheets", Json::array()}, {"folders", Json::array()}};
        const Json filtered{{"sheets", Json::array({mage})}, {"folders", Json::array({group, team})}};
        Json full = filtered;
        full["folders"].push_back({{"id", "z"}, {"name", "Other"}});
        full["sheets"].push_back({{"id", "s"}, {"name", "Sibling"}, {"folderId", "t"}});
        std::ofstream(path) << full;
        for (bool reopened : {false, true})
        {
            ResourceManager resources;
            ServerProtocol protocol(resources);
            PermissionManager permissions(resources, "host");
            SheetManager sheets(campaign);
            sheets.registerCommands(protocol, permissions);
            permissions.registerUser("alice");
            permissions.registerUser("bob");
            auto list = [&](const UserId &user) { return sheets.visibleTree(user, permissions); };
            auto assign = [&](const UserId &user, Json level) {
                return protocol.dispatch("sheets.setAccess", CommandContext{"host"}, {{"id", "m"}, {"userId", user}, {"access", level}});
            };
            if (!reopened)
            {
                if (list("alice") != empty) return 1;
                assign("alice", "read");
                assign("bob", "write");
            }
            if (list("alice") != filtered || list("bob") != filtered || list("host") != full) return 1;
            if (Json::parse(std::ifstream(path)).at("sheets").at(0).at("access") != Json{{"alice", "read"}, {"bob", "write"}}) return 1;
            permissions.applyPreset("host", "alice", PermissionPreset::Master);
            if (list("alice") != full) return 1;
            permissions.applyPreset("host", "alice", PermissionPreset::Player);
            if (list("alice") != filtered) return 1;
            if (reopened)
            {
                fs::rename(path, path.string() + ".backup");
                fs::create_directory(path);
                try { assign("alice", nullptr); return 1; } catch (const std::exception &) {}
                if (list("alice") != filtered) return 1;
                fs::remove(path);
                fs::rename(path.string() + ".backup", path);
                permissions.applyPreset("host", "alice", PermissionPreset::Master);
                assign("alice", nullptr);
                if (list("alice") != full) return 1;
                permissions.applyPreset("host", "alice", PermissionPreset::Player);
                if (list("alice") != empty || list("bob") != filtered) return 1;
            }
        }
    }
}
