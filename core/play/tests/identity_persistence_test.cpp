#include "stored_host.hpp"
#include "golarion/play/session_client.hpp"
#include "golarion/play/session_server.hpp"
#include "golarion/play/user_token.hpp"

#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using namespace golarion::play;
    using Json = nlohmann::json;
    namespace fs = std::filesystem;

    void check(bool condition, const char *message)
    {
        if (!condition) throw std::runtime_error(message);
    }

    template<typename Function> bool fails(Function function)
    {
        try { function(); }
        catch (const std::exception &) { return true; }
        return false;
    }

    struct TestDirectory
    {
        fs::path path;
        TestDirectory()
        {
            path = fs::absolute(fs::current_path()) / ("identity-test-" + UserToken::generate().value());
            check(fs::create_directory(path), "cannot create owned test directory");
        }
        ~TestDirectory()
        {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    };

    using Fixture = test::StoredHost;

    std::string readText(const fs::path &path)
    {
        std::ifstream file(path, std::ios::binary);
        check(static_cast<bool>(file), "cannot read fixture file");
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    void writeText(const fs::path &path, const std::string &text)
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
        check(static_cast<bool>(file), "cannot write fixture file");
    }

    void roundTripAndIssuancePolicy()
    {
        TestDirectory directory;
        Fixture checkState(directory.path);
        checkState.permissions.registerUser("alice");
        const auto token = checkState.protocol.issueUserToken("alice");
        {
            SessionServer server("host", {}, directory.path);
            SessionClient alice;
            const auto joined = alice.resumeSession("127.0.0.1", server.startHosting("127.0.0.1", 0), SessionCode(server.getSessionCode()), UserToken(token)).get();
            check(joined.userId == "alice" && !joined.userToken, "original client credential did not resume the membership");
        }
        const auto accounts = directory.path / "identity" / "permissions.json";
        const auto tokens = accounts.parent_path() / "tokens.json";
        const auto ts = fs::last_write_time(tokens);
        const auto beforeTokens = readText(tokens);
        checkState.permissions.applyPreset("host", "alice", PermissionPreset::Spectator);
        check(fs::last_write_time(tokens) == ts && readText(tokens) == beforeTokens, "permission mutation rewrote credentials");
        checkState.permissions.registerUser("bob");
        const auto beforeUsers = readText(accounts);
        const auto ps = fs::last_write_time(accounts);
        check(fails([&] { checkState.protocol.issueUserToken("alice"); }), "existing token reissued");
        check(fails([&] { checkState.protocol.issueUserToken("missing"); }), "unknown user issued a token");
        auto bob = checkState.protocol.issueUserToken("bob");
        check(fs::last_write_time(accounts) == ps && readText(accounts) == beforeUsers, "token issuance rewrote permissions");
        { SessionServer reopen("host", {}, directory.path); }
        Fixture reopened(directory.path);
        check(reopened.protocol.resolveUserToken(bob) == "bob" && reopened.permissions.getPermissions("alice") == permissionsForPreset(PermissionPreset::Spectator), "reopening lost persisted identity data");
        fs::remove(tokens);
        check(fails([&] { SessionServer incomplete("host", {}, directory.path); }), "missing token file silently regenerated");
    }

    void rejectBrokenSplitFiles()
    {
        TestDirectory directory;
        { SessionServer create("host", {}, directory.path); }
        const auto accounts = directory.path / "identity" / "permissions.json";
        const auto tokens = accounts.parent_path() / "tokens.json";
        const auto original = readText(accounts);
        auto invalid = Json::parse(original);
        invalid["users"][0]["permissions"] = 0;
        writeText(accounts, invalid.dump());
        check(fails([&] { SessionServer bad("host", {}, directory.path); }), "split file accepted incomplete host permissions");
        check(readText(accounts) == invalid.dump(), "invalid account data was overwritten");
        writeText(accounts, original);
        auto credentials = Json::parse(readText(tokens));
        credentials["tokens"].push_back({{"userId", "unregistered"}, {"token", UserToken::generate().value()}});
        writeText(tokens, credentials.dump());
        check(fails([&] { SessionServer bad("host", {}, directory.path); }), "split file accepted an orphan credential");
        check(readText(tokens) == credentials.dump(), "invalid credential was overwritten");
    }

    void writeFailuresDoNotCommitCredentials()
    {
        TestDirectory directory;
        const auto archive = directory.path / "identity" / "tokens.json";
        const auto backup = directory.path / "before.json";
        Fixture fixture(directory.path);
        fixture.permissions.registerUser("alice");
        fixture.permissions.registerUser("bob");
        const auto alice = fixture.protocol.issueUserToken("alice");
        const auto saved = readText(archive);
        fs::rename(archive, backup);
        check(fs::create_directory(archive), "cannot create failing destination");
        check(fails([&] { fixture.protocol.issueUserToken("bob"); }), "token returned despite archive replacement failure");
        check(fixture.protocol.resolveUserToken(alice) == "alice" && readText(backup) == saved, "failed write damaged existing credential");
        for (const auto &entry : fs::directory_iterator(directory.path))
        {
            check(entry.path().filename().string().find(".tmp.") == std::string::npos, "failed write leaked a temporary file");
        }
        fs::remove(archive);
        fs::rename(backup, archive);
        const auto bob = fixture.protocol.issueUserToken("bob");
        Fixture restored(directory.path);
        check(restored.protocol.resolveUserToken(alice) == "alice" && restored.protocol.resolveUserToken(bob) == "bob", "failed issuance committed an unusable credential or lost the configured path");
    }

    void writeColdRestartFixture(const fs::path &archive, const fs::path &credential)
    {
        Fixture fixture(archive);
        fixture.permissions.registerUser("alice");
        fixture.permissions.applyPreset("host", "alice", PermissionPreset::Master);
        writeText(credential, fixture.protocol.issueUserToken("alice"));
    }

    void readColdRestartFixture(const fs::path &archive, const fs::path &credential)
    {
        Fixture fixture(archive);
        const auto token = readText(credential);
        check(token.size() == 16, "client credential contains more than the original token");
        check(fixture.protocol.resolveUserToken(token) == "alice" && fixture.permissions.getPermissions("alice") == permissionsForPreset(PermissionPreset::Master), "cold restart did not preserve identity and permissions");
    }
}

int main(int argc, char *argv[])
{
    try
    {
        if (argc == 4 && std::string_view(argv[1]) == "--write") writeColdRestartFixture(argv[2], argv[3]);
        else if (argc == 4 && std::string_view(argv[1]) == "--read") readColdRestartFixture(argv[2], argv[3]);
        else
        {
            check(argc == 1, "invalid persistence test arguments");
            roundTripAndIssuancePolicy();
            writeFailuresDoNotCommitCredentials();
            rejectBrokenSplitFiles();
        }
        std::cout << "identity persistence: PASS\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << "identity persistence: " << error.what() << '\n';
        return 1;
    }
}
