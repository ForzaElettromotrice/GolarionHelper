#include "race_catalog_fixture.hpp"
#include "host_client.hpp"
#include "golarion/play/client_sheet_replica.hpp"
#include "golarion/play/sheet_manager.hpp"
#include "golarion/play/session_server.hpp"
#include "golarion/character/spell_definition_json.hpp"
#include "golarion/character/spell_definition_manager.hpp"

#include <algorithm>
#include <chrono>
#include <atomic>
#include <future>
#include <thread>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>

namespace
{
    std::map<std::string, std::string> archivedSheetNames(const std::filesystem::path &directory)
    {
        using namespace golarion::play;
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        CampaignLibrary library(resources, directory);
        std::map<std::string, std::string> names;
        for (const auto &row : resources.invoke<CampaignLibrary::ListSignature>("library.list", "host").entries)
            if (row.kind == LibraryEntryKind::Sheet) names.emplace(row.id, row.name);
        return names;
    }

    bool checkCastReplies(const std::filesystem::path &root)
    {
        using namespace golarion;
        using namespace golarion::play;
        using Json = nlohmann::json;
        std::filesystem::create_directory(root);
        SessionServer host("host", std::nullopt, root);
        SessionClient client;
        golarion::play::test::connectHost(client, host, host.startHosting("127.0.0.1", 0));
        const auto id = client.createLibraryEntry(LibraryCreateKind::Sheet, "Caster").get().at("id").get<std::string>();
        auto spell = spellDefinitionToJson(SpellDefinitionManager::instance().get("magicMissile"));
        spell["id"] = "custom.pulse";
        spell["maxTargetsExpression"] = "2";
        spell["effects"] = Json::array({{{"id", "speed"}, {"type", "movementBoundedBonus"}, {"description", "Velocità"},
            {"bonusType", "enhancement"}, {"expression", "@strMod + 0 / @strMod"}, {"maximumPercent", 200}}});
        const Json wand{{"id", "custom.wand"}, {"name", "Bacchetta"}, {"weightGrams", 10}, {"volumeMilliliters", 1},
            {"tags", Json::array()}, {"usagePools", Json::array({{{"id", "charges"}, {"capacity", 3}}})},
            {"effects", Json::array({{{"id", "spell"}, {"type", "spellGrant"}, {"casterLevelExpression", "5"}, {"activation", "possessed"}, {"spellId", "custom.pulse"},
                {"usage", {{"type", "sharedPool"}, {"poolId", "charges"}, {"cost", 1}}}}})}};
        const auto action = [](const char *method, Json args) { return Json{{"method", method}, {"args", std::move(args)}}; };
        const auto strength = [&](int value) { return action("setAbilityBaseValue", {{"type", "str"}, {"baseValue", value}}); };
        client.updateSheet(id, Json::array({action("addCustomSpellDefinition", {{"definition", spell}}),
            action("addCustomItemDefinition", {{"definition", wand}}),
            action("addItem", {{"definition", {{"id", "wand"}, {"itemDefinitionId", "custom.wand"}}}}), strength(14)})).get();
        client.openSheet(id).get();
        const auto grant = client.toView<SessionSection::OpenSheets>().at(id).replica->view->grantedSpells.at(0).id;
        std::promise<Json> event, failedCastEvent;
        auto notification = event.get_future(), failedNotification = failedCastEvent.get_future();
        SessionClient observer;
        const auto reader = observer.joinSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode())).get();
        client.setLibraryAccess(id, reader.userId, LibraryAccess::Read).get();
        observer.on_event("sheets.updated", [&, count = 0](const auto &, const auto &payload) mutable {
            if (count++ == 0) event.set_value(payload);
            else failedCastEvent.set_value(payload);
        });
        observer.openSheet(id).get();
        const auto cast = action("consumeGrantedSpell", {{"id", grant}});
        try { client.updateSheet(id, Json::array({strength(10), cast, action("invalid", Json::object())})).get(); return false; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return false; }
        const auto reply = client.updateSheet(id, Json::array({cast, strength(18), cast, strength(10)})).get();
        if (notification.wait_for(std::chrono::seconds(5)) != std::future_status::ready) return false;
        const auto snapshot = notification.get();
        if (snapshot.size() != 2 || snapshot.at("id") != id || !snapshot.at("sheet").is_object()) return false;
        const auto &results = reply.at("results");
        if (reply.at("id") != id || results.size() != 2 || results[0].at("index") != 0 || results[1].at("index") != 2) return false;
        for (const auto &entry : results)
        {
            const auto &out = entry.at("spellCast");
            if (out.at("maxTargets") != 2 || !out.at("metamagic").is_null() || out.at("effects").size() != 1) return false;
        }
        if (results[0]["spellCast"]["effects"][0]["expression"] != "2" || results[1]["spellCast"]["effects"][0]["expression"] != "4") return false;
        const auto incomplete = client.updateSheet(id, Json::array({cast})).get();
        if (incomplete.at("results") != Json::array({{{"index", 0}, {"spellCastError", "exportFailed"}}})) return false;
        if (failedNotification.wait_for(std::chrono::seconds(5)) != std::future_status::ready) return false;
        const auto updated = failedNotification.get();
        if (updated.size() != 2 || updated.at("id") != id ||
            updated.at("sheet") != Json::parse(std::ifstream(root / "sheets" / ("sheet-" + id + ".json"))) ||
            observer.toView<SessionSection::OpenSheets>().at(id).replica->view->grantedSpells.at(0).remaining != 0) return false;
        // The last charge was spent: a second attempt is a rejected cast, not an export warning.
        try { client.updateSheet(id, Json::array({cast})).get(); return false; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return false; }

        observer.closeSheet(id).get();
        client.updateSheet(id, Json::array({action("setAlignment", {{"alignment", "neutral"}}), action("setRace", {{"raceDefinitionId", "dwarf"}}),
            action("setFavoredClass", {{"type", "wizard"}}), action("setAbilityBaseValue", {{"type", "int"}, {"baseValue", 14}}),
            action("addClassLevel", {{"type", "wizard"}})})).get();
        client.openSheet(id).get();
        const auto casting = client.toView<SessionSection::OpenSheets>().at(id).replica->view->spellcastings.castings.at(0);
        const auto group = std::get<PreparedSpellcastingView>(casting.state).groups.at(0).grant.id;
        const Json slot{{"groupId", group}, {"spellLevel", 1}, {"index", 0}};
        const auto preparedCast = action("consumePreparedSpell", {{"castingId", casting.id}, {"slot", slot}});
        client.updateSheet(id, Json::array({action("addSpellToRepertoire", {{"castingId", casting.id}, {"spellId", "custom.pulse"}}),
            action("prepareSpell", {{"castingId", casting.id}, {"slots", Json::array({slot})}, {"definition", {{"spellId", "custom.pulse"}}}})})).get();
        const auto paid = client.updateSheet(id, Json::array({preparedCast, action("setNotes", {{"notes", "After casting"}})})).get();
        if (paid.at("results") != incomplete.at("results")) return false;
        client.openSheet(id).get();
        const auto view = client.toView<SessionSection::OpenSheets>().at(id).replica->view;
        const auto &prepared = std::get<PreparedSpellcastingView>(view->spellcastings.castings.at(0).state);
        if (view->notes != "After casting" || !std::ranges::any_of(prepared.groups.at(0).slots, [&](const auto &entry) {
            return entry.slot == SpellSlotId{group, 1, 0} && entry.state == PreparedSpellSlotState::Consumed;
        })) return false;

        const auto sorcerer = client.createLibraryEntry(LibraryCreateKind::Sheet, "Sorcerer").get().at("id").get<std::string>();
        client.updateSheet(sorcerer, Json::array({action("setAbilityBaseValue", {{"type", "cha"}, {"baseValue", 12}}),
            action("setAlignment", {{"alignment", "neutral"}}),
            action("setRace", {{"raceDefinitionId", "dwarf"}}), action("setFavoredClass", {{"type", "sorcerer"}}),
            action("addClassLevel", {{"type", "sorcerer"}})})).get();
        client.openSheet(sorcerer).get();
        const auto sorcererCasting = client.toView<SessionSection::OpenSheets>().at(sorcerer).replica->view->spellcastings.castings.at(0);
        const auto quota = std::ranges::find_if(sorcererCasting.repertoireDetails.quotas,
            [](const auto &entry) { return entry.remainingByLevel.contains(0); });
        if (quota == sorcererCasting.repertoireDetails.quotas.end()) return false;
        const auto learn = action("selectRepertoireSpell", {{"castingId", sorcererCasting.id},
            {"selection", {{"quotaId", quota->grant.id}, {"spellLevel", 0}, {"spellId", "rayOfFrost"}}}});
        const auto cantrip = action("castCantrip", {{"castingId", sorcererCasting.id}, {"definition", {{"spellId", "rayOfFrost"}}}});
        const auto casts = client.updateSheet(sorcerer, Json::array({learn, cantrip, cantrip})).get().at("results");
        if (casts.size() != 2 || casts.at(0).at("spellCast") != casts.at(1).at("spellCast")
            || casts.at(0).at("spellCast").at("effects").empty()
            || casts.at(0).at("spellCast").at("spellPenetration").at("bonus") != 1) return false;

        const auto arcanist = client.createLibraryEntry(LibraryCreateKind::Sheet, "Arcanist").get().at("id").get<std::string>();
        client.updateSheet(arcanist, Json::array({action("setAlignment", {{"alignment", "neutral"}}),
            action("setRace", {{"raceDefinitionId", "dwarf"}}), action("setFavoredClass", {{"type", "arcanist"}}),
            action("addClassLevel", {{"type", "arcanist"}})})).get();
        client.openSheet(arcanist).get();
        const auto flexible = client.toView<SessionSection::OpenSheets>().at(arcanist).replica->view->spellcastings.castings.at(0);
        const auto &groups = std::get<FlexibleSpellcastingView>(flexible.state).preparationGroups;
        const auto cantrips = std::ranges::find_if(groups, [](const auto &g) { return g.grant.dailyCapacityByLevel.contains(0); });
        if (cantrips == groups.end()) return false;
        const Json preparation{{"groupId", cantrips->grant.id}, {"spellLevel", 0}, {"index", 0}};
        const auto flexibleCast = action("castFlexibleCantrip", {{"castingId", flexible.id}, {"definition", {{"preparation", preparation}}}});
        const auto flexibleResults = client.updateSheet(arcanist, Json::array({
            action("addSpellToRepertoire", {{"castingId", flexible.id}, {"spellId", "rayOfFrost"}}),
            action("prepareFlexibleSpell", {{"castingId", flexible.id}, {"preparation", preparation}, {"definition", {{"spellId", "rayOfFrost"}}}}),
            flexibleCast, flexibleCast})).get().at("results");
        return flexibleResults.size() == 2 && flexibleResults[0].at("spellCast") == flexibleResults[1].at("spellCast")
            && !flexibleResults[0].at("spellCast").at("effects").empty();
    }

    golarion::play::SessionLibraryList awaitList(const golarion::play::SessionClient &client, std::size_t sheets, std::size_t folders)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        do
        {
            const auto list = client.toView<golarion::play::SessionSection::Library>();
            if (list && list->sheets.size() == sheets && list->folders.size() == folders) return *list;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (std::chrono::steady_clock::now() < deadline);
        throw std::runtime_error("Timed out waiting for sheet list event");
    }
}

int main()
{
    golarion::test::loadRaceFixtures();
    namespace fs = std::filesystem;
    using namespace golarion::play;
    const auto root = fs::temp_directory_path() / ("golarion-sheet-index-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
    const auto folder = root / "sheets";
    if (!archivedSheetNames(root).empty() || fs::exists(folder)) return 1;
    fs::create_directory(folder);
    const auto index = folder / "index.json";
    std::ofstream(index) << R"({"folders":[],"sheets":[{"id":"a","name":"Mago"},{"id":"b","name":"Mago"}]})";
    std::ofstream(folder / "a.json") << "not a valid sheet";
    const auto initialNames = archivedSheetNames(root);
    if (initialNames.size() != 2 || initialNames.at("a") != "Mago" || initialNames.at("b") != "Mago") return 1;
    for (const char *invalid : {"{", "{}", R"([{"id":"a","name":"Mago"}])", R"([{"id":"a"}])", R"([{"id":"a","name":" "}])",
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
    if (!checkCastReplies(root / "cast-replies")) return 1;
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
            if (event != SessionEvent::LibraryListUpdated) return;
            ++firstCalls;
            const auto list = local.toView<SessionSection::Library>();
            const bool removed = local.unsubscribe(once);
            entered.set_value();
            // A different thread must be able to read while this observer is still running.
            const bool unlocked = reading.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
            completed.set_value(unlocked && removed && event == SessionEvent::LibraryListUpdated && list && list->sheets.empty());
        });
        const auto persistent = local.subscribe([&](SessionEvent event) { if (event == SessionEvent::LibraryListUpdated) ++deliveries; });
        if (local.toView<SessionSection::Library>()) return 1;
        golarion::play::test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        if (entered.get_future().wait_for(std::chrono::seconds(5)) != std::future_status::ready) return 1;
        const auto initial = local.toView<SessionSection::Library>();
        readerDone.set_value();
        if (!completed.get_future().get() || !initial || !initial->folders.empty()) return 1;

        id = local.createLibraryEntry(LibraryCreateKind::Sheet, " Mago ").get().at("id").get<std::string>();
        const auto other = local.createLibraryEntry(LibraryCreateKind::Sheet, "Mago").get().at("id").get<std::string>();
        if (id == other || archivedSheetNames(root).size() != 2) return 1;
        const auto sheet = Json::parse(std::ifstream(folder / ("sheet-" + id + ".json")));
        if (sheet.at("identity").at("name") != "Mago") return 1;
        {
            ClientSheetManager clientSheets;
            for (const auto &key : {id, other})
                clientSheets.applyOpen(key, {{"id", key}, {"access", "write"}, {"sheet", sheet}});
            const auto snapshots = clientSheets.openViews();
            auto edited = sheet;
            edited["notes"] = "New note";
            clientSheets.applyUpdate({{"id", id}, {"sheet", edited}});
            const auto &current = clientSheets.openViews().at(id).replica;
            if (clientSheets.openViews().at(other).replica != snapshots.at(other).replica ||
                current == snapshots.at(id).replica || current->view->notes != "New note" ||
                snapshots.at(id).replica->view->notes == "New note") return 1;
            const auto confirmed = current;
            try { clientSheets.applyUpdate({{"id", id}, {"sheet", Json::object()}}); return 1; }
            catch (const std::exception &) {}
            if (clientSheets.openViews().at(id).replica != confirmed) return 1;
            clientSheets.applyClose(id, {{"id", id}, {"closed", true}});
            clientSheets.applyUpdate({{"id", id}, {"sheet", edited}});
            if (clientSheets.openViews().contains(id) || confirmed->view->notes != "New note") return 1;
        }
        if (local.deleteLibraryEntry(other).get().at("id") != other || fs::exists(folder / ("sheet-" + other + ".json"))) return 1;
        if (!local.unsubscribe(throwing)) return 1;
        if (!host.sendEvent("host", "library.list", Json::object())) return 1;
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
        golarion::play::test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        if (archivedSheetNames(root).at(id) != "Mago") return 1;
        const auto diskSheet = folder / ("sheet-" + id + ".json");
        fs::rename(diskSheet, folder / "offline.json");
        try { local.openSheet(id).get(); return 1; } catch (const ProtocolError &) {}
        if (local.closeSheet(id).get().at("closed") != false) return 1;
        fs::rename(folder / "offline.json", diskSheet);
        if (local.openSheet(id).get().at("access") != "write") return 1;
        fs::rename(index, folder / "backup.json");
        fs::create_directory(index); // Block the atomic index replacement.
        const auto typedRoot = awaitList(local, 1, 0);
        if (!typedRoot.folders.empty() || typedRoot.sheets.size() != 1 || typedRoot.sheets.front().folderId
            || typedRoot.sheets.front().id != id || typedRoot.sheets.front().name != "Mago") return 1;
        try { local.deleteLibraryEntry(id).get(); return 1; } catch (const std::exception &) {}
        if (!fs::is_regular_file(folder / ("sheet-" + id + ".json"))) return 1;
        fs::remove(index);
        fs::rename(folder / "backup.json", index);
        local.deleteLibraryEntry(id).get();
        awaitList(local, 0, 0);
        if (!local.toView<SessionSection::OpenSheets>().empty()) return 1;
        try { local.deleteLibraryEntry("../index").get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return 1; }
        if (!archivedSheetNames(root).empty() || fs::exists(folder / ("sheet-" + id + ".json"))) return 1;
    }
    std::string parent, child, sheet;
    {
        SessionServer host("host", std::nullopt, root);
        SessionClient local;
        golarion::play::test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        parent = local.createLibraryEntry(LibraryCreateKind::Folder, "PNG").get().at("id");
        child = local.createLibraryEntry(LibraryCreateKind::Folder, "Alleati", parent).get().at("id");
        sheet = local.createLibraryEntry(LibraryCreateKind::Sheet, "Merisiel", child).get().at("id");
        SessionClient player;
        const auto admission = player.joinSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode())).get();
        auto hidden = awaitList(player, 0, 0);
        if (!hidden.folders.empty() || !hidden.sheets.empty()) return 1;
        try { player.openSheet(sheet).get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
        const auto opened = local.openSheet(sheet).get();
        const auto saved = Json::parse(std::ifstream(folder / ("sheet-" + sheet + ".json")));
        if (opened.at("id") != sheet || opened.at("access") != "write" || opened.at("sheet") != saved) return 1;
        local.setLibraryAccess(sheet, admission.userId, LibraryAccess::Read).get();
        for (int i = 0; i < 2; ++i)
        {
            const auto readOnly = player.openSheet(sheet).get();
            if (readOnly.at("access") != "read" || readOnly.at("sheet") != saved) return 1;
            const auto view = player.toView<SessionSection::OpenSheets>().at(sheet);
            if (view.access != LibraryAccess::Read || view.replica->view->identity.name != "Merisiel") return 1;
        }
        std::promise<Json> readerUpdate, writerUpdate;
        auto readerResult = readerUpdate.get_future(), writerResult = writerUpdate.get_future();
        std::atomic<int> readerEvents = 0, writerEvents = 0;
        player.on_event("sheets.updated", [&](const auto &, const auto &payload) { if (++readerEvents == 1) readerUpdate.set_value(payload); });
        local.on_event("sheets.updated", [&](const auto &, const auto &payload) { if (++writerEvents == 1) writerUpdate.set_value(payload); });
        const Json notes{{"method", "setNotes"}, {"args", {{"notes", "Session notes"}}}};
        const Json damage{{"method", "damage"}, {"args", {{"amount", 3}, {"lethality", "lethal"}}}};
        Json update{{"id", sheet}, {"changes", Json::array({notes, damage, damage})}};
        try { player.updateSheet(sheet, update.at("changes")).get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
        auto invalid = update;
        invalid["changes"].push_back({{"method", "toView"}, {"args", Json::object()}});
        try { local.updateSheet(sheet, invalid.at("changes")).get(); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return 1; }
        if (local.openSheet(sheet).get().at("sheet") != saved) return 1;
        const Json acknowledgement{{"id", sheet}, {"results", Json::array()}};
        if (local.updateSheet(sheet, update.at("changes")).get() != acknowledgement) return 1;
        if (readerResult.wait_for(std::chrono::seconds(5)) != std::future_status::ready ||
            writerResult.wait_for(std::chrono::seconds(5)) != std::future_status::ready) return 1;
        const auto event = readerResult.get();
        if (event.size() != 2 || event != writerResult.get() || event.at("id") != sheet || event.at("sheet").at("notes") != "Session notes" ||
            event.at("sheet").at("hitPoints").at("damageTaken") != 6 ||
            event.at("sheet") != Json::parse(std::ifstream(folder / ("sheet-" + sheet + ".json")))) return 1;
        const auto updated = player.toView<SessionSection::OpenSheets>().at(sheet).replica->view;
        if (updated->notes != "Session notes" || updated->hitPoints.current != updated->hitPoints.max - 6 ||
            player.closeSheet(sheet).get().at("closed") != true || !player.toView<SessionSection::OpenSheets>().empty() ||
            player.closeSheet(sheet).get().at("closed") != false ||
            local.closeSheet(sheet).get().at("closed") != true) return 1;
        local.setLibraryAccess(sheet, admission.userId, LibraryAccess::Write).get();
        update["changes"] = Json::array({damage});
        auto first = local.updateSheet(sheet, update.at("changes"));
        auto second = player.updateSheet(sheet, update.at("changes"));
        if (first.get() != acknowledgement || second.get() != acknowledgement) return 1;
        if (local.openSheet(sheet).get().at("sheet").at("hitPoints").at("damageTaken") != 12) return 1;
        player.openSheet(sheet).get();
        if (readerEvents != 1 || writerEvents != 1) return 1;
        const auto visible = awaitList(player, 1, 2);
        if (visible.sheets.size() != 1 || visible.sheets.front().id != sheet || visible.sheets.front().folderId != child
            || visible.folders.size() != 2) return 1;
        for (const auto &entry : visible.folders)
        {
            if (entry.id == parent && entry.name == "PNG" && !entry.parentId) continue;
            if (entry.id == child && entry.name == "Alleati" && entry.parentId == parent) continue;
            return 1;
        }
        const auto unchanged = player.toView().libraryList;
        if (player.toView<SessionSection::Library>() != unchanged) return 1;
        const std::string unrelated = local.createLibraryEntry(LibraryCreateKind::Folder, "Privata").get().at("id");
        awaitList(local, 1, 3);
        player.getParticipants().get();
        if (player.toView<SessionSection::Library>() != unchanged) return 1;
        local.applyPermissionPreset(admission.userId, PermissionPreset::Master).get();
        awaitList(player, 1, 3);
        local.applyPermissionPreset(admission.userId, PermissionPreset::Player).get();
        awaitList(player, 1, 2);
        std::promise<void> downgraded;
        const auto beforeDowngrade = player.toView<SessionSection::OpenSheets>().at(sheet).replica;
        const auto subscription = player.subscribe([&](SessionEvent e) {
            if (e == SessionEvent::OpenSheetsUpdated && player.toView<SessionSection::OpenSheets>().at(sheet).access == LibraryAccess::Read)
                downgraded.set_value();
        });
        local.setLibraryAccess(sheet, admission.userId, LibraryAccess::Read).get();
        if (downgraded.get_future().wait_for(std::chrono::seconds(5)) != std::future_status::ready) return 1;
        player.unsubscribe(subscription);
        if (player.toView<SessionSection::OpenSheets>().at(sheet).replica != beforeDowngrade) return 1;
        local.setLibraryAccess(sheet, admission.userId, std::nullopt).get();
        awaitList(player, 0, 0);
        if (!player.toView<SessionSection::OpenSheets>().empty()) return 1;
        if (player.closeSheet(sheet).get().at("closed") != false) return 1;
        player.disconnectFromHost();
        if (player.toView<SessionSection::Library>()) return 1;
        local.setLibraryAccess(sheet, admission.userId, LibraryAccess::Read).get();
        player.resumeSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode()), *admission.userToken).get();
        awaitList(player, 1, 2);
        player.openSheet(sheet).get();
        SessionClient replacement;
        replacement.resumeSession("127.0.0.1", *host.toView().listeningPort, SessionCode(host.getSessionCode()), *admission.userToken).get();
        if (replacement.closeSheet(sheet).get().at("closed") != false) return 1;
        replacement.openSheet(sheet).get();
        player.disconnectFromHost();
        if (!player.toView<SessionSection::OpenSheets>().empty() || !replacement.toView<SessionSection::OpenSheets>().contains(sheet)) return 1;
        if (replacement.closeSheet(sheet).get().at("closed") != true) return 1;
        local.deleteLibraryEntry(unrelated).get();
        const auto file = folder / ("sheet-" + sheet + ".json");
        const auto before = Json::parse(std::ifstream(file));
        const auto copy = local.duplicateLibrarySheet(sheet).get();
        const auto copyId = copy.at("id").get<std::string>();
        auto expectedCopy = before;
        expectedCopy["identity"]["name"] = copy.at("name");
        if (copyId == sheet || Json::parse(std::ifstream(folder / ("sheet-" + copyId + ".json"))) != expectedCopy) return 1;
        local.deleteLibraryEntry(copyId).get();
        auto rejects = [](std::future<Json> reply) {
            try { reply.get(); }
            catch (const ProtocolError &e) { return e.code() == ProtocolErrorCode::InvalidRequest; }
            return false;
        };
        if (!rejects(local.deleteLibraryEntry("missing"))
            || !rejects(local.moveLibraryEntry(parent, child)) || !rejects(local.moveLibraryEntry(child, child))
            || !rejects(local.moveLibraryEntry(child, sheet))
            || !rejects(local.createLibraryEntry(LibraryCreateKind::Sheet, "A", sheet))) return 1;
        local.moveLibraryEntry(child, std::nullopt).get();
        local.moveLibraryEntry(parent, child).get();
        local.moveLibraryEntry(sheet, parent).get();
        if (Json::parse(std::ifstream(file)) != before) return 1;
    }
    {
        SessionServer host("host", std::nullopt, root);
        SessionClient local;
        golarion::play::test::connectHost(local, host, host.startHosting("127.0.0.1", 0));
        const std::string direct = local.createLibraryEntry(LibraryCreateKind::Sheet, "Diretta", child).get().at("id");
        const std::string sibling = local.createLibraryEntry(LibraryCreateKind::Folder, "Giocatori").get().at("id");
        const std::string keep = local.createLibraryEntry(LibraryCreateKind::Sheet, "Merisiel", sibling).get().at("id");
        auto sheetFile = [&](const std::string &entry) { return folder / ("sheet-" + entry + ".json"); };
        fs::rename(index, folder / "backup.json");
        fs::create_directory(index);
        const auto files = [&] {
            std::set<fs::path> result;
            for (const auto &entry : fs::directory_iterator(folder)) result.insert(entry.path().filename());
            return result;
        };
        const auto beforeFailure = files();
        try { local.duplicateLibrarySheet(keep).get(); return 1; } catch (const std::exception &) {}
        try { local.createLibraryEntry(LibraryCreateKind::Sheet, "Not committed", child).get(); return 1; } catch (const std::exception &) {}
        try { local.moveLibraryEntry(keep, child).get(); return 1; } catch (const std::exception &) {}
        try { local.deleteLibraryEntry(child).get(); return 1; } catch (const std::exception &) {}
        if (files() != beforeFailure || !fs::is_regular_file(sheetFile(sheet)) || !fs::is_regular_file(sheetFile(direct))) return 1;
        fs::remove(index);
        fs::rename(folder / "backup.json", index);
        if (local.deleteLibraryEntry(child).get() != Json{{"id", child}}) return 1;
        if (fs::exists(sheetFile(sheet)) || fs::exists(sheetFile(direct)) || !fs::is_regular_file(sheetFile(keep))) return 1;
        const auto reopened = archivedSheetNames(root);
        if (reopened.size() != 1 || reopened.at(keep) != "Merisiel") return 1;
        const auto saved = Json::parse(std::ifstream(index));
        if (saved.at("folders").size() != 1 || saved.at("folders").at(0).at("id") != sibling) return 1;
    }
    {
        ResourceManager resources;
        ServerProtocol protocol(resources);
        PermissionManager permissions(resources, "host");
        CampaignLibrary library(resources);
        SheetManager sheets(library);
        library.registerCommands(protocol, sheets, [&sheets](const auto &ids) { sheets.forgetEntries(ids); });
        sheets.registerCommands(protocol, permissions);
        const auto connection = protocol.registerConnection();
        for (const auto command : {"sheets.open", "sheets.close", "sheets.update", "library.setAccess", "library.create", "library.delete", "library.move"})
        {
            try { protocol.dispatch(command, protocol.makeContext(connection), Json::object()); return 1; }
            catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return 1; }
        }
        permissions.registerUser("alice");
        protocol.bindUser(connection, "alice");
        const auto actor = protocol.makeContext(connection);
        auto mutationsForbidden = [&] {
            for (const auto command : {"library.setAccess", "library.create", "library.delete", "library.move"})
            {
                try { protocol.dispatch(command, actor, Json::object()); return false; }
                catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::Forbidden) return false; }
            }
            return true;
        };
        if (!mutationsForbidden()) return 1;
        for (const auto flag : {Permission::Permission1, Permission::Permission2, Permission::Permission3})
            permissions.updatePermissions("host", "alice", PermissionSet{}, flag);
        auto list = [&] { return sheets.visibleTree(*actor.userId); };
        const Json empty{{"folders", Json::array()}, {"sheets", Json::array()}};
        if (list() != empty) return 1;
        permissions.updatePermissions("host", "alice", Permission::ManageSheets, PermissionSet{});
        for (const auto &payload : {Json{{"kind", "folder"}, {"name", "  "}}, Json{{"kind", "sheet"}, {"name", 2}}, Json{{"kind", "sheet"}, {"name", "A"}, {"id", "external"}}, Json{{"kind", "image"}, {"name", "A"}}, Json{{"name", "Missing kind"}}})
        {
            try { protocol.dispatch("library.create", actor, payload); }
            catch (const ProtocolError &e) { if (e.code() == ProtocolErrorCode::InvalidRequest) continue; }
            return 1;
        }
        for (const auto name : {"library.list", "sheets.create", "sheets.folders.create", "sheets.move", "library.move"})
        {
            try { protocol.dispatch(name, actor, {{"id", "missing"}}); return 1; }
            catch (const ProtocolError &e) {
                if (e.code() != (std::string_view(name) == "library.move" ? ProtocolErrorCode::InvalidRequest : ProtocolErrorCode::UnknownCommand)) return 1;
            }
        }
        const auto bag = protocol.dispatch("library.create", actor, Json{{"kind", "folder"}, {"name", "Giocatori"}});
        const auto nested = protocol.dispatch("library.create", actor, Json{{"kind", "folder"}, {"name", "Vuota"}, {"parentId", bag.at("id")}});
        const auto created = protocol.dispatch("library.create", actor, Json{{"kind", "sheet"}, {"name", "Guerriero"}, {"parentId", bag.at("id")}});
        const auto snapshot = list();
        auto nestedEntry = nested;
        nestedEntry["parentId"] = bag.at("id");
        auto sheetEntry = created;
        sheetEntry["folderId"] = bag.at("id");
        sheetEntry["access"] = "write";
        const auto &folders = snapshot.at("folders");
        if (folders != Json::array({bag, nestedEntry}) && folders != Json::array({nestedEntry, bag})) return 1;
        if (snapshot.at("sheets") != Json::array({sheetEntry})) return 1;
        protocol.dispatch("library.delete", actor, Json{{"id", bag.at("id")}});
        if (list() != empty) return 1;
        try { protocol.dispatch("library.delete", actor, Json{{"id", created.at("id")}}); return 1; }
        catch (const ProtocolError &e) { if (e.code() != ProtocolErrorCode::InvalidRequest) return 1; }
        if (!resources.invoke<CampaignLibrary::ListSignature>("library.list", "host").entries.empty()) return 1;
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
        Json filtered{{"sheets", Json::array({mage})}, {"folders", Json::array({group, team})}};
        Json full = filtered;
        full["folders"].push_back({{"id", "z"}, {"name", "Other"}});
        full["sheets"].push_back({{"id", "s"}, {"name", "Sibling"}, {"folderId", "t"}});
        auto archive = full;
        archive["images"] = Json::array({{{"id", "map"}, {"name", "Map"}, {"format", "png"}, {"parentId", "z"}, {"access", {{"bob", "read"}}}}});
        std::ofstream(path) << archive;
        Json writable = filtered;
        writable["folders"].push_back({{"id", "z"}, {"name", "Other"}});
        writable["images"] = Json::array({{{"id", "map"}, {"name", "Map"}, {"folderId", "z"}, {"access", "read"}}});
        full["images"] = writable["images"];
        full["images"][0]["access"] = "write";
        writable["sheets"][0]["access"] = "write";
        filtered["sheets"][0]["access"] = "read";
        for (auto &entry : full["sheets"]) entry["access"] = "write";
        for (bool reopened : {false, true})
        {
            ResourceManager resources;
            ServerProtocol protocol(resources);
            PermissionManager permissions(resources, "host");
            CampaignLibrary library(resources, campaign);
            SheetManager sheets(library);
            library.registerCommands(protocol, sheets, [&sheets](const auto &ids) { sheets.forgetEntries(ids); });
            sheets.registerCommands(protocol, permissions);
            permissions.registerUser("alice");
            permissions.registerUser("bob");
            if (resources.invoke<CampaignLibrary::AccessSignature>("library.access", "bob", "map") != LibraryAccess::Read) return 1;
            auto list = [&](const UserId &user) { return sheets.visibleTree(user); };
            auto assign = [&](const UserId &user, Json level) {
                return protocol.dispatch("library.setAccess", CommandContext{"host"}, {{"id", "m"}, {"userId", user}, {"access", level}});
            };
            if (!reopened)
            {
                if (list("alice") != empty) return 1;
                assign("alice", "read");
                assign("bob", "write");
            }
            if (list("alice") != filtered || list("bob") != writable || list("host") != full) return 1;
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
                if (list("alice") != empty || list("bob") != writable) return 1;
            }
        }
    }
}
