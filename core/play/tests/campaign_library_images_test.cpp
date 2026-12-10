#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_error.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"
#include "golarion/play/user_token.hpp"
#include "image_fixtures.hpp"
#include "host_client.hpp"
#include "golarion/play/session_server.hpp"
#include <thread>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>

namespace
{
    using namespace golarion::play;
    namespace fs = std::filesystem;
    using Bytes = std::span<const std::uint8_t>;
    using Kind = LibraryEntryKind;

    void check(bool result, const char *reason)
    {
        if (!result) throw std::runtime_error(reason);
    }

    template<typename Error, typename F> bool rejects(F run)
    {
        try { run(); }
        catch (const Error &) { return true; }
        return false;
    }

    bool matches(const fs::path &path, Bytes expected)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file) return false;
        const std::vector<std::uint8_t> actual{std::istreambuf_iterator<char>{file}, {}};
        return std::ranges::equal(actual, expected);
    }

    void checkNetworkImport(const fs::path &root)
    {
        const auto campaign = root / "network";
        fs::create_directory(campaign);
        SessionServer server("host", {}, campaign);
        const auto port = server.startHosting("127.0.0.1", 0);
        SessionClient host, player;
        test::connectHost(host, server, port);
        const auto admission = player.joinSession("127.0.0.1", port, SessionCode(server.getSessionCode())).get();
        const auto path = root / "Map.png";
        std::vector<std::uint8_t> data(std::begin(test::pixelPng), std::end(test::pixelPng));
        data.resize(2 * 1024 * 1024 + 17, 0xab);
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(data.data()), data.size());
        check(rejects<ProtocolError>([&] { player.importImage(path).get(); }), "Player uploaded without permission");
        const auto folder = host.createLibraryEntry(LibraryCreateKind::Folder, "Hidden").get().at("id").get<std::string>();
        host.updatePermissions(admission.userId, Permission::ImportImages, {}).get();
        check(rejects<ProtocolError>([&] { player.importImage(path, folder).get(); }), "Import revealed a hidden folder");
        host.importImage(path, folder).get();
        const auto id = player.importImage(path).get().at("id").get<std::string>();
        check(matches(campaign / "images" / (id + ".png"), data), "Network import changed bytes");
        for (int i = 0; i < 200; ++i)
        {
            const auto theirs = player.toView<SessionSection::Library>();
            const auto ours = host.toView<SessionSection::Library>();
            if (ours && ours->images.size() == 2 && theirs && theirs->images.size() == 1
                && theirs->images.front().id == id && theirs->folders.empty()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        throw std::runtime_error("Import did not publish the filtered library tree");
    }

    void checkImports(const fs::path &campaign)
    {
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        permissions.registerUser("gm");
        permissions.registerUser("reader");
        permissions.updatePermissions("host", "gm", Permission::ManageLibrary | Permission::ImportImages, {});
        const auto import = [&](const UserId &actor, std::string name, std::optional<std::string> folder, Bytes data) {
            return resources.invoke<CampaignLibrary::ImportImageSignature>("library.importImage", actor, std::move(name), std::move(folder), data);
        };
        const auto images = campaign / "images";
        const auto index = campaign / "sheets" / "index.json";
        const auto fileCount = [&] { return std::distance(fs::directory_iterator(images), fs::directory_iterator{}); };
        std::string png, jpeg, webp, gif;
        {
            CampaignLibrary library(resources, campaign);
            check(rejects<PermissionDenied>([&] { import("reader", "Cave", {}, test::pixelPng); })
                && rejects<std::invalid_argument>([&] { import("unknown", "Cave", {}, test::pixelPng); }), "Import did not require a registered library manager");
            check(rejects<std::invalid_argument>([&] { import("gm", " ", {}, test::pixelPng); })
                && rejects<std::invalid_argument>([&] { import("gm", "Map", "unknown", test::pixelPng); })
                && rejects<std::invalid_argument>([&] { import("gm", "Empty", {}, {}); })
                && rejects<std::invalid_argument>([&] { import("gm", "Fake.png", {}, Bytes{test::pixelPng}.last(4)); })
                && rejects<std::invalid_argument>([&] { import("gm", "Truncated", {}, Bytes{test::pixelPng}.first(8)); }), "Invalid import accepted");
            {
                std::vector<std::uint8_t> oversized(CampaignLibrary::MaximumImageBytes + 1);
                std::ranges::copy(test::pixelPng, oversized.begin());
                check(rejects<std::invalid_argument>([&] { import("gm", "Too large", {}, oversized); }), "Oversized image accepted");
            }
            check(library.list("host").entries.empty() && fs::is_empty(campaign), "Rejected import wrote metadata or files");
            library.addEntry("maps", Kind::Folder, "Maps");
            library.addEntry("nested", Kind::Folder, "Encounter", "maps");
            library.addEntry("sheet", Kind::Sheet, "Scout", "nested");
            std::ofstream(library.sheetPath("sheet"), std::ios::binary) << "sheet payload";
            png = import("gm", "../Map.jpg", "maps", test::pixelPng);
            jpeg = import("host", "Cover", {}, test::pixelJpeg);
            webp = import("gm", "../Map.jpg", {}, test::pixelWebP);
            gif = import("gm", "Scout", "nested", test::pixelGif);
            for (const auto &entry : library.list("host").entries)
                if (entry.kind == Kind::Image) check(entry.pixelWidth == 1 && entry.pixelHeight == 1, "Incorrect imported image dimensions");
            check(png != webp && fileCount() == 4 && !fs::exists(campaign / "Map.jpg"), "Labels were used as file paths or IDs");
            check(matches(images / (png + ".png"), test::pixelPng) && matches(images / (jpeg + ".jpeg"), test::pixelJpeg)
                && matches(images / (webp + ".webp"), test::pixelWebP) && matches(images / (gif + ".gif"), test::pixelGif), "Imported bytes or detected format changed");
            check(rejects<std::invalid_argument>([&] { import("gm", "Not a folder", png, test::pixelGif); }), "Accepted a file as destination");
            auto archive = nlohmann::json::parse(std::ifstream(index));
            const auto &rows = archive.at("images");
            const auto row = std::ranges::find_if(rows, [&](const auto &entry) { return entry.at("id") == png; });
            check(rows.size() == 4 && row != rows.end() && *row == nlohmann::json{{"id", png}, {"name", "../Map.jpg"}, {"parentId", "maps"}, {"format", "png"}},
                "The index must contain metadata only");
            check(library.list("reader").entries.empty(), "Import implicitly shared an image");
            library.moveEntry(png, "nested");
            library.setAccess(png, "reader", LibraryAccess::Write);
            check(rejects<PermissionDenied>([&] { import("reader", "Another", {}, test::pixelGif); }), "File write access authorized imports");

            const auto before = library.list("host");
            fs::rename(index, index.parent_path() / "backup.json");
            fs::create_directory(index); // Force the index commit to fail after writing or staging payloads.
            check(rejects<std::runtime_error>([&] { import("gm", "Uncommitted", "maps", test::pixelPng); })
                && rejects<std::runtime_error>([&] { library.removeEntry("nested"); }), "Blocked index unexpectedly committed");
            check(library.list("host") == before && fileCount() == 4 && matches(images / (png + ".png"), test::pixelPng)
                && matches(images / (gif + ".gif"), test::pixelGif) && fs::is_regular_file(library.sheetPath("sheet")), "Failed transaction lost files or leaked an unindexed copy");
            fs::remove(index);
            fs::rename(index.parent_path() / "backup.json", index);
            fs::rename(images, campaign / "saved-images");
            std::ofstream(images).put('x'); // Also reject a blocked payload directory without changing the index.
            check(rejects<std::runtime_error>([&] { import("host", "Unwritten", {}, test::pixelWebP); }) && library.list("host") == before,
                "Failed payload write published metadata");
            fs::remove(images);
            fs::rename(campaign / "saved-images", images);
        }
        {
            CampaignLibrary reopened(resources, campaign);
            check(reopened.list("reader").entries.size() == 3 && reopened.access("reader", png) == LibraryAccess::Write
                && matches(images / (png + ".png"), test::pixelPng), "Restart lost the image, its new path in the tree or its grants");
            for (const auto &entry : reopened.list("host").entries)
                if (entry.kind == Kind::Image) check(entry.pixelWidth == 1 && entry.pixelHeight == 1, "Incorrect reopened image dimensions");
            reopened.removeEntry(jpeg);
            check(!fs::exists(images / (jpeg + ".jpeg")) && fileCount() == 3, "Direct deletion left the managed copy or deleted siblings");
            reopened.removeEntry("nested");
            check(reopened.list("reader").entries.empty() && fileCount() == 1 && matches(images / (webp + ".webp"), test::pixelWebP)
                && !fs::exists(reopened.sheetPath("sheet")), "Recursive deletion did not remove exactly the selected subtree");
        }
    }
}

int main()
{
    try
    {
        const auto root = fs::temp_directory_path() / ("golarion-image-test-" + UserToken::generate().value());
        check(fs::create_directory(root), "Cannot create temporary campaign");
        struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
        checkImports(root);
        checkNetworkImport(root);
    }
    catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
