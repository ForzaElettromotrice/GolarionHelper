#include "golarion/play/permission_manager.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace
{
    using namespace golarion::play;

    constexpr std::array<Permission, 8> Flags{Permission::Permission1, Permission::Permission2, Permission::Permission3, Permission::ManageSheets, Permission::Permission5, Permission::ChangePermissions, Permission::ImportImages, Permission::ManageAudio};
    constexpr std::array<std::string_view, 8> Features{
        "permissions.registerUser", "permissions.getHostId", "permissions.getPermissions", "permissions.hasPermissions",
        "permissions.getDisplayName", "permissions.setDisplayName", "permissions.undoRegistration", "permissions.containsUser"
    };

    void check(bool value, const char *message) { if (!value) throw std::runtime_error(message); }

    template<typename Function> bool rejects(Function function)
    {
        try { function(); }
        catch (const std::invalid_argument &) { return true; }
        return false;
    }

    PermissionSet combination(unsigned index)
    {
        PermissionSet result;
        for (std::size_t flag = 0; flag < Flags.size(); ++flag) if ((index >> flag) % 2 != 0) result.add(Flags[flag]);
        return result;
    }

    void bootstrapAndDetachedChecks()
    {
        static_assert(!std::is_copy_constructible_v<PermissionManager> && !std::is_move_constructible_v<PermissionManager>);
        ResourceManager resources;
        PermissionManager permissions(resources, "real-host");
        check(permissions.getHostId() == "real-host" && permissions.getPermissions("real-host") == PermissionSet::all(), "host identity or permissions are wrong");
        resources.invoke<PermissionManager::RegisterUserSignature>("permissions.registerUser", "alice", "");
        permissions.registerUser("Alice");
        check(permissions.getPermissions("alice") == permissionsForPreset(PermissionPreset::Player), "new user did not receive Player permissions");
        check(!permissions.hasPermissions("alice", Permission::ChangePermissions), "registration granted administrative permissions");
        check(permissions.hasPermissions("alice", {}) && !permissions.hasPermissions("alice", PermissionSet::all()), "empty/all permission checks are wrong");
        auto copy = permissions.getPermissions("alice");
        copy.add(Permission::Permission5);
        check(!permissions.hasPermissions("alice", Permission::Permission5), "returned permissions alias internal state");
        const auto initial = permissions.getPermissions("alice");
        check(rejects([&] { permissions.registerUser("alice"); }), "duplicate user accepted");
        check(rejects([&] { permissions.registerUser("real-host"); }), "duplicate host accepted");
        for (const UserId invalid : {"", " ", "bad id", "bad\tid", "bad\nid", "bad\x7f"})
        {
            check(rejects([&] { permissions.registerUser(invalid); }), "invalid user ID accepted");
            ResourceManager empty;
            check(rejects([&] { PermissionManager manager(empty, invalid); }), "invalid host ID accepted");
            empty.registerFeature<void()>(Features.front(), [] {});
        }
        check(rejects([&] { permissions.getPermissions("unknown"); }), "unknown user returned permissions");
        check(rejects([&] { permissions.hasPermissions("unknown", {}); }), "unknown user passed an empty requirement");
        check(rejects([&] { permissions.hasPermissions("alice", static_cast<Permission>(256)); }), "unknown permission accepted");
        check(initial == permissions.getPermissions("alice"), "failed validation changed users");
    }

    void completeMutationPolicy()
    {
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        permissions.registerUser("actor");
        permissions.registerUser("target");
        for (unsigned actorFlags = 0; actorFlags < 256; ++actorFlags)
        {
            for (const bool targetCanModify : {false, true})
            {
                for (const auto permission : Flags)
                {
                    for (const bool enabled : {false, true})
                    {
                        for (const UserId target : {"target", "actor", "host"})
                        {
                            const auto actor = combination(actorFlags);
                            auto targetPermissions = permissionsForPreset(PermissionPreset::Player);
                            if (targetCanModify) targetPermissions.add(Permission::ChangePermissions);
                            permissions.updatePermissions("host", "actor", actor, PermissionSet::fromMask(PermissionSet::all().toMask() ^ actor.toMask()));
                            permissions.updatePermissions("host", "target", targetPermissions, PermissionSet::fromMask(PermissionSet::all().toMask() ^ targetPermissions.toMask()));
                            const bool expected = actor.hasAll(Permission::ChangePermissions) && target == "target" && permission != Permission::ChangePermissions;
                            const bool accepted = !rejects([&] { permissions.updatePermissions("actor", target, enabled ? PermissionSet(permission) : PermissionSet{}, enabled ? PermissionSet{} : PermissionSet(permission)); });
                            check(accepted == expected, "delegate mutation policy mismatch");
                            if (!accepted) check(permissions.getPermissions("actor") == actor && permissions.getPermissions("target") == targetPermissions, "denied mutation changed data");
                            else
                            {
                                auto after = targetPermissions;
                                if (enabled) after.add(permission);
                                else after.remove(permission);
                                check(permissions.getPermissions("target") == after && permissions.getPermissions("actor") == actor, "mutation affected the wrong flags or participant");
                            }
                            check(permissions.getPermissions("host") == PermissionSet::all(), "host permissions changed");
                        }
                    }
                }
            }
        }
        permissions.registerUser("ordinary");
        for (const auto permission : Flags)
        {
            for (const bool enabled : {false, true})
            {
                permissions.updatePermissions("host", "ordinary", enabled ? PermissionSet(permission) : PermissionSet{}, enabled ? PermissionSet{} : PermissionSet(permission));
                check(permissions.hasPermissions("ordinary", permission) == enabled, "host cannot freely assign/revoke a permission");
                check(rejects([&] { permissions.updatePermissions("host", "host", enabled ? PermissionSet(permission) : PermissionSet{}, enabled ? PermissionSet{} : PermissionSet(permission)); }), "host permissions are mutable");
            }
        }
        const auto before = permissions.getPermissions("ordinary");
        check(rejects([&] { permissions.updatePermissions("missing", "ordinary", Permission::Permission1, PermissionSet{}); }), "unknown actor changed permissions");
        check(rejects([&] { permissions.updatePermissions("host", "missing", Permission::Permission1, PermissionSet{}); }), "unknown target changed permissions");
        check(rejects([&] { permissions.updatePermissions("host", "ordinary", static_cast<Permission>(3), PermissionSet{}); }), "combined enum value accepted as one permission");
        check(before == permissions.getPermissions("ordinary"), "invalid mutation changed data");
    }

    void presetsAndImmediateRevocation()
    {
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        permissions.registerUser("delegate");
        permissions.registerUser("target");
        permissions.updatePermissions("host", "delegate", Permission::ChangePermissions, PermissionSet{});
        for (const auto preset : {PermissionPreset::Master, PermissionPreset::Player, PermissionPreset::Spectator})
        {
            for (const bool delegatedTarget : {false, true})
            {
                permissions.updatePermissions("host", "target", delegatedTarget ? PermissionSet(Permission::ChangePermissions) : PermissionSet{}, delegatedTarget ? PermissionSet{} : PermissionSet(Permission::ChangePermissions));
                permissions.updatePermissions("host", "target", Permission::Permission5, PermissionSet{});
                if (preset == PermissionPreset::Spectator && delegatedTarget) {
                    check(rejects([&] { permissions.applyPreset("delegate", "target", preset); }), "delegate revoked another delegation");
                    permissions.applyPreset("host", "target", preset);
                } else permissions.applyPreset("delegate", "target", preset);
                auto expected = permissionsForPreset(preset);
                if (delegatedTarget && preset != PermissionPreset::Spectator) expected.add(Permission::ChangePermissions);
                check(permissions.getPermissions("target") == expected, "preset merged ordinary flags or changed ChangePermissions");
                permissions.updatePermissions("host", "target", PermissionSet{}, Permission::Permission1);
                check(!permissions.hasPermissions("target", Permission::Permission1), "preset remained an inherited role");
            }
        }
        const auto before = permissions.getPermissions("target");
        check(rejects([&] { permissions.applyPreset("delegate", "delegate", PermissionPreset::Master); }), "delegate applied a preset to itself");
        check(rejects([&] { permissions.applyPreset("delegate", "host", PermissionPreset::Spectator); }), "delegate changed host through a preset");
        check(rejects([&] { permissions.applyPreset("host", "host", PermissionPreset::Spectator); }), "preset changed immutable host permissions");
        check(rejects([&] { permissions.applyPreset("host", "target", static_cast<PermissionPreset>(99)); }), "unknown preset accepted");
        check(rejects([&] { permissions.applyPreset("missing", "target", PermissionPreset::Master); }), "unknown actor applied preset");
        check(rejects([&] { permissions.applyPreset("host", "missing", PermissionPreset::Master); }), "unknown target accepted a preset");
        check(before == permissions.getPermissions("target"), "failed preset changed data");
        permissions.updatePermissions("host", "delegate", PermissionSet{}, Permission::ChangePermissions);
        check(rejects([&] { permissions.updatePermissions("delegate", "target", Permission::Permission2, PermissionSet{}); }), "revoked authority remained cached");
        check(rejects([&] { permissions.applyPreset("delegate", "target", PermissionPreset::Master); }), "revoked actor could still apply a preset");
    }

    void registryIntegrationAndLifetime()
    {
        ResourceManager resources;
        resources.registerFeature<int()>("unrelated", [] { return 12; });
        {
            PermissionManager permissions(resources, "host");
            check(resources.invoke<PermissionManager::GetHostIdSignature>("permissions.getHostId") == "host", "host feature is wrong");
            // Direct mutations must not reserve names in the internal feature registry.
            for (const auto name : {"permissions.updatePermissions", "permissions.applyPreset"})
            {
                resources.registerFeature<void()>(name, [] {});
                resources.unregisterFeature(name);
            }
            resources.invoke<PermissionManager::RegisterUserSignature>("permissions.registerUser", "alice", "");
            permissions.updatePermissions("host", "alice", Permission::Permission5, PermissionSet{});
            check(resources.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", "alice", Permission::Permission5), "single permission feature is wrong");
            check(resources.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", "alice", Permission::MovePlayerPieces | Permission::Permission5), "combined permission feature is wrong");
            permissions.applyPreset("host", "alice", PermissionPreset::Spectator);
            check(!resources.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", "alice", Permission::MovePlayerPieces | Permission::Permission5), "partial match satisfied combined permissions");
            check(resources.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", "alice") == permissionsForPreset(PermissionPreset::Spectator), "preset feature is wrong");
            resources.invoke<PermissionManager::RegisterUserSignature>("permissions.registerUser", "bob", "Bob");
            resources.invoke<void(const UserId &)>("permissions.undoRegistration", "bob");
            check(rejects([&] { permissions.getPermissions("bob"); }), "registration rollback retained a user");
            check(rejects([&] { PermissionManager duplicate(resources, "another-host"); }), "duplicate provider accepted");
            check(resources.invoke<PermissionManager::GetHostIdSignature>("permissions.getHostId") == "host", "collision removed original provider");
        }
        for (const auto feature : Features)
        {
            check(rejects([&] { resources.invoke<void()>(feature); }), "feature survived provider destruction");
            resources.registerFeature<void()>(feature, [] {});
            resources.unregisterFeature(feature);
        }
        for (const auto collision : Features)
        {
            resources.registerFeature<int()>(collision, [] { return 42; });
            check(rejects([&] { PermissionManager failed(resources, "host"); }), "feature collision accepted");
            check(resources.invoke<int()>(collision) == 42, "rollback removed the colliding provider");
            for (const auto other : Features)
            {
                if (other == collision) continue;
                resources.registerFeature<void()>(other, [] {});
                resources.unregisterFeature(other);
            }
            resources.unregisterFeature(collision);
        }
        check(resources.invoke<int()>("unrelated") == 12, "cleanup removed an unrelated feature");
        PermissionManager retry(resources, "retry-host");
        check(retry.getHostId() == "retry-host", "provider could not be recreated");
    }

    void concurrentAccessAndIndependentInstances()
    {
        ResourceManager resources;
        PermissionManager permissions(resources, "host");
        std::atomic<int> commits{0};
        std::vector<std::future<void>> workers;
        for (int index = 0; index < 8; ++index)
        {
            workers.push_back(std::async(std::launch::async, [&, index]
            {
                const auto userId = "user-" + std::to_string(index);
                permissions.registerUser(userId, userId);
                ++commits;
                for (int iteration = 0; iteration < 50; ++iteration)
                {
                    permissions.updatePermissions("host", userId, Permission::Permission5, PermissionSet{});
                    check(permissions.hasPermissions(userId, Permission::Permission5), "concurrent mutation was lost");
                    permissions.applyPreset("host", userId, PermissionPreset::Spectator);
                    check(permissions.getPermissions(userId) == permissionsForPreset(PermissionPreset::Spectator), "concurrent preset left mixed state");
                    check(permissions.getPermissions("host") == PermissionSet::all(), "concurrent mutation changed host permissions");
                }
            }));
        }
        for (auto &worker : workers) worker.get();
        check(commits == 8, "concurrent registrations were lost");
        workers.clear();
        std::atomic<int> registered{0};
        for (int index = 0; index < 8; ++index) workers.push_back(std::async(std::launch::async, [&] { if (!rejects([&] { permissions.registerUser("same-user"); })) ++registered; }));
        for (auto &worker : workers) worker.get();
        check(registered == 1, "concurrent duplicate registration succeeded more than once");

        ResourceManager otherResources;
        PermissionManager other(otherResources, "host");
        other.registerUser("user-0");
        other.updatePermissions("host", "user-0", Permission::ChangePermissions, PermissionSet{});
        check(!permissions.hasPermissions("user-0", Permission::ChangePermissions), "independent managers share state");
    }
}

int main()
{
    try
    {
        bootstrapAndDetachedChecks();
        completeMutationPolicy();
        presetsAndImmediateRevocation();
        registryIntegrationAndLifetime();
        concurrentAccessAndIndependentInstances();
        std::cout << "PermissionManager: PASS\n";
        return 0;
    }
    catch (const std::exception &error) { std::cerr << "PermissionManager: " << error.what() << '\n'; return 1; }
}
