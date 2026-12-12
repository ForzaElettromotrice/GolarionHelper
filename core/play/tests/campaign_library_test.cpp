#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"
#include "golarion/play/server_protocol.hpp"
#include "golarion/play/sheet_manager.hpp"
#include "image_fixtures.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace
{
    using namespace golarion::play;
    using Kind = LibraryEntryKind;
    using Access = LibraryAccess;
    static_assert(Permission::ManageLibrary == Permission::ManageSheets);

    void check(bool result, const char *reason)
    {
        if (!result) throw std::runtime_error(reason);
    }

    template<typename F> bool rejects(F run)
    {
        try { run(); }
        catch (const std::invalid_argument &) { return true; }
        return false;
    }

    void checkLibrary()
    {
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        permissions.registerUser("alice");
        permissions.registerUser("bob");
        const auto list = [&](const UserId &user) { return resources.invoke<CampaignLibrary::ListSignature>("library.list", user); };
        const auto access = [&](const UserId &user, const std::string &id) { return resources.invoke<CampaignLibrary::AccessSignature>("library.access", user, id); };

        CampaignLibrary library(resources);
        check(list("host").entries.empty(), "A new library is not empty");
        library.addEntry("parent", Kind::Folder, "Campaign");
        library.addEntry("nested", Kind::Folder, "Chapter", "parent");
        library.addEntry("empty", Kind::Folder, "Private", "parent");
        library.addEntry("sheet", Kind::Sheet, "Scout", "nested");
        const auto image = library.importImage("host", "Scout", "nested", test::pixelPng);
        const auto secret = library.importImage("host", "Secret", "nested", test::pixelGif);
        library.addEntry("root-file", Kind::Sheet, "At root");
        const auto full = list("host");
        check(full.entries.size() == 7 && list("alice").entries.empty(), "Unassigned files or empty folders have the wrong visibility");
        for (const auto &row : full.entries)
        {
            const auto expected = row.kind == Kind::Folder ? std::nullopt : std::optional{Access::Write};
            check(row.access == expected && access("host", row.id) == expected, "Manager list and access disagree");
        }
        check(!access("host", "missing") && !access("alice", "missing"), "Access granted to a missing file");
        check(rejects([&] { list("stranger"); }) && rejects([&] { access("stranger", image); }), "Unknown user accepted");

        library.setAccess(image, "alice", Access::Read);
        library.setAccess("sheet", "alice", Access::Write);
        library.setAccess("root-file", "bob", Access::Read);
        CampaignLibraryView expected{{
            {image, "nested", "Scout", Kind::Image, Access::Read, 1, 1},
            {"nested", "parent", "Chapter", Kind::Folder, std::nullopt},
            {"parent", std::nullopt, "Campaign", Kind::Folder, std::nullopt},
            {"sheet", "nested", "Scout", Kind::Sheet, Access::Write}
        }};
        std::ranges::sort(expected.entries, {}, &LibraryEntryView::id);
        const auto alice = list("alice");
        check(alice == expected, "Player did not get exactly the two files and their shared path");
        check(list("bob") == CampaignLibraryView{{{"root-file", std::nullopt, "At root", Kind::Sheet, Access::Read}}}, "Users share grants");
        for (const auto &row : alice.entries) check(access("alice", row.id) == row.access, "Player list and access disagree");
        check(!access("alice", secret), "A visible folder granted access to a sibling");

        permissions.applyPreset("host", "alice", PermissionPreset::Master);
        check(list("alice") == full && access("alice", image) == Access::Write, "Manager override not reflected");
        permissions.applyPreset("host", "alice", PermissionPreset::Spectator);
        check(list("alice").entries.size() == full.entries.size() && access("alice", "sheet") == Access::Read && access("alice", secret) == Access::Read, "Spectator must see all entries without write access");
        permissions.updatePermissions("host", "alice", Permission::WriteSharedSheets, {});
        check(access("alice", "sheet") == Access::Write && access("alice", secret) == Access::Read, "Explicit write capability did not respect file grants");
        permissions.applyPreset("host", "alice", PermissionPreset::Player);
        check(list("alice") == expected, "Removing global permission destroyed explicit grants");
        library.setAccess(image, "alice", Access::Write);
        library.setAccess("sheet", "alice", std::nullopt);
        check(list("alice").entries.size() == 3 && access("alice", image) == Access::Write, "Remaining file lost its path or its access");
        library.setAccess(image, "alice", std::nullopt);
        check(list("alice").entries.empty() && !access("alice", image) && alice == expected, "Revocation left visible paths or changed an old snapshot");

        check(rejects([&] { library.addEntry(image, Kind::Sheet, "Duplicate ID"); })
            && rejects([&] { library.addEntry("x", Kind::Folder, "Folder", image); })
            && rejects([&] { library.addEntry("x", Kind::Sheet, "Orphan", "unknown"); })
            && rejects([&] { library.addEntry("x", Kind::Image, "Missing content"); })
            && rejects([&] { library.addEntry("x", Kind::Folder, "Cycle", "x"); })
            && rejects([&] { library.setAccess("parent", "alice", Access::Write); })
            && rejects([&] { library.setAccess("missing", "alice", Access::Read); })
            && rejects([&] { library.setAccess("sheet", "stranger", Access::Write); }), "Invalid metadata or grant accepted");
        check(list("host") == full && list("alice").entries.empty(), "Rejected changes modified the index");
    }

    void checkSheetCommandsShareTheIndex()
    {
        using Json = nlohmann::json;
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        permissions.registerUser("alice");
        CampaignLibrary library(resources);
        SheetManager sheets(library);
        ServerProtocol protocol(resources);
        library.registerCommands(protocol, sheets, [&sheets](const auto &ids) { sheets.forgetEntries(ids); });
        sheets.registerCommands(protocol, permissions);
        const auto host = [&](const char *name, const Json &p) { return protocol.dispatch(name, CommandContext{"host"}, p); };
        const auto list = [&] { return resources.invoke<CampaignLibrary::ListSignature>("library.list", "alice"); };
        const auto access = [&](const std::string &id) { return resources.invoke<CampaignLibrary::AccessSignature>("library.access", "alice", id); };
        const auto folder = host("library.create", {{"kind", "folder"}, {"name", "Party"}}).at("id").get<std::string>();
        const auto sheet = host("library.create", {{"kind", "sheet"}, {"name", "Scout"}, {"parentId", folder}}).at("id").get<std::string>();
        library.addEntry("maps", Kind::Folder, "Maps");
        const auto mapId = library.importImage("host", "Cave", "maps", test::pixelPng);
        host("library.setAccess", {{"id", mapId}, {"userId", "alice"}, {"access", "read"}});
        host("library.setAccess", {{"id", mapId}, {"userId", "alice"}, {"access", "write"}});
        check(access(mapId) == Access::Write, "Image write grant was not applied");
        host("library.setAccess", {{"id", mapId}, {"userId", "alice"}, {"access", nullptr}});
        check(!access(mapId) && list().entries.empty(), "Revoking image access left its path visible");
        host("library.setAccess", {{"id", mapId}, {"userId", "alice"}, {"access", "read"}});
        const auto artOnly = list();
        const auto imageTree = sheets.visibleTree("alice");
        check(artOnly.entries.size() == 2 && imageTree.at("sheets").empty() && imageTree.at("images").at(0).at("id") == mapId && imageTree.at("folders").at(0).at("id") == "maps", "Library event omitted visible image or its path");

        host("library.setAccess", {{"id", sheet}, {"userId", "alice"}, {"access", "read"}});
        check(list().entries.size() == 4 && access(sheet) == Access::Read, "Sheet commands did not populate the library");
        library.setAccess(sheet, "alice", Access::Write);
        check(protocol.dispatch("sheets.open", CommandContext{"alice"}, {{"id", sheet}}).at("access") == "write", "Opening used a stale sheet grant");
        try { protocol.dispatch("library.delete", CommandContext{"alice"}, {{"id", sheet}}); throw std::runtime_error("File write access allowed deletion"); }
        catch (const ProtocolError &e) { check(e.code() == ProtocolErrorCode::Forbidden, "Expected forbidden for a file writer"); }
        const Json changes = Json::array({{{"method", "setNotes"}, {"args", {{"notes", "In memory"}}}}});
        permissions.applyPreset("host", "alice", PermissionPreset::Spectator);
        check(protocol.dispatch("sheets.open", CommandContext{"alice"}, {{"id", sheet}}).at("access") == "read", "Spectator opened an editable sheet");
        try { protocol.dispatch("sheets.update", CommandContext{"alice"}, {{"id", sheet}, {"changes", changes}}); throw std::runtime_error("Spectator changed a previously writable sheet"); }
        catch (const ProtocolError &e) { check(e.code() == ProtocolErrorCode::Forbidden, "Expected forbidden for a spectator"); }
        permissions.applyPreset("host", "alice", PermissionPreset::Player);
        protocol.dispatch("sheets.update", CommandContext{"alice"}, {{"id", sheet}, {"changes", changes}});
        check(host("sheets.open", {{"id", sheet}}).at("sheet").at("notes") == "In memory"
            && !std::filesystem::exists("sheet-" + sheet + ".json"), "In-memory campaigns must not write sheet files");
        const auto duplicate = [&](const std::string &id) { return host("library.duplicateSheet", {{"id", id}}); };
        check(rejects([&] { duplicate(folder); }) && rejects([&] { duplicate(mapId); }), "Only sheets can be duplicated");
        check(rejects([&] { protocol.dispatch("library.duplicateSheet", CommandContext{"alice"}, {{"id", sheet}}); }), "Sheet writer duplicated a library entry");
        const auto firstCopy = duplicate(sheet);
        check(firstCopy.at("name") == "Scout(1)" && firstCopy.at("id") != sheet, "Expected first numbered copy");
        host("library.create", {{"kind","sheet"},{"name","Scout(3)"},{"parentId",folder}});
        host("library.create", {{"kind","sheet"},{"name","Scout(20)"}});
        const auto secondCopy = duplicate(firstCopy.at("id"));
        check(secondCopy.at("name") == "Scout(4)", "Duplicate did not use the highest sibling suffix");
        auto expected = host("sheets.open", {{"id",sheet}}).at("sheet");
        expected["identity"]["name"] = "Scout(4)";
        check(host("sheets.open", {{"id",secondCopy.at("id")}}).at("sheet") == expected, "Copied document differs");
        check(!access(secondCopy.at("id")), "Duplicate unexpectedly inherited explicit file access");
        check(rejects([&] { host("sheets.open", {{"id", mapId}}); })
            && rejects([&] { host("library.setAccess", {{"id", folder}, {"userId", "alice"}, {"access", "write"}}); })
            && rejects([&] { host("sheets.move", {{"id", mapId}, {"folderId", folder}}); })
            && rejects([&] { host("sheets.delete", {{"id", mapId}}); }), "Sheet commands accepted an image ID");

        host("library.move", {{"id", mapId}, {"parentId", folder}});
        check(sheets.visibleTree("alice").at("images").at(0).at("folderId") == folder && access(mapId) == Access::Read, "Moving image lost its path or access");
        host("library.move", {{"id", mapId}, {"parentId", "maps"}});
        host("library.move", {{"id", sheet}, {"parentId", nullptr}});
        check(list().entries.size() == 3 && !sheets.visibleTree("alice").at("sheets").at(0).contains("folderId"), "Moving a sheet kept its old path");
        library.moveEntry(sheet, folder);
        check(sheets.visibleTree("alice").at("sheets").at(0).at("folderId") == folder, "Sheet tree did not observe a library move");
        host("library.delete", {{"id", folder}});
        check(list() == artOnly && !access(sheet) && sheets.visibleTree("alice") == imageTree, "Subtree deletion did not remove the same metadata and grants");
        host("library.delete", {{"id", mapId}});
        check(list().entries.empty(), "Deleted image remained visible");
        check(!protocol.dispatch("sheets.close", CommandContext{"alice"}, {{"id", sheet}}).at("closed").get<bool>(), "Deletion kept an open viewer");
    }

    void checkFeatureLifetime()
    {
        ResourceManager resources;
        resources.registerFeature<int()>("library.access", [] { return 7; });
        check(rejects([&] { CampaignLibrary collision(resources); }), "Registered over an existing feature");
        check(resources.invoke<int()>("library.access") == 7, "Removed the other provider");
        resources.unregisterFeature("library.access");
        resources.registerFeature<int()>("library.importImage", [] { return 11; });
        check(rejects([&] { CampaignLibrary collision(resources); }), "Overwrote an existing import provider");
        check(resources.invoke<int()>("library.importImage") == 11, "Removed the other import provider");
        resources.unregisterFeature("library.importImage");
        { CampaignLibrary retry(resources); }
        resources.registerFeature<void()>("library.list", [] {});
        resources.registerFeature<void()>("library.access", [] {});
        resources.registerFeature<void()>("library.importImage", [] {});
    }
}

int main()
{
    try { checkLibrary(); checkSheetCommandsShareTheIndex(); checkFeatureLifetime(); }
    catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
