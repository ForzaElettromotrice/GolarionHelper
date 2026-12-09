#pragma once

#include "golarion/play/permission_set.hpp"
#include "golarion/play/permission_error.hpp"
#include "golarion/play/resource_manager.hpp"
#include "golarion/play/user_id.hpp"

#include <cstddef>
#include <functional>
#include <filesystem>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace golarion::play
{
    struct UserPermissionsSaveData;

    class PermissionManager final
    {
    public:
        using RegisterUserSignature = void(UserId, std::string);
        using GetHostIdSignature = UserId();
        using GetPermissionsSignature = PermissionSet(const UserId &);
        using HasPermissionsSignature = bool(const UserId &, PermissionSet);
        using GetDisplayNameSignature = std::string(const UserId &);

        PermissionManager(ResourceManager &resources, UserId hostId, std::filesystem::path storagePath = {});
        ~PermissionManager();
        PermissionManager(const PermissionManager &) = delete;
        PermissionManager &operator=(const PermissionManager &) = delete;
        PermissionManager(PermissionManager &&) = delete;
        PermissionManager &operator=(PermissionManager &&) = delete;

        void registerUser(UserId userId, std::string displayName = {});
        void registerCommands(std::function<void()> changed = {});
        UserId getHostId() const;
        PermissionSet getPermissions(const UserId &userId) const;
        bool hasPermissions(const UserId &userId, PermissionSet required) const;
        PermissionSet updatePermissions(const UserId &actorId, const UserId &targetId, PermissionSet grant, PermissionSet revoke);
        PermissionSet applyPreset(const UserId &actorId, const UserId &targetId, PermissionPreset preset);

    private:
        struct UserState
        {
            PermissionSet permissions;
            std::string displayName;
        };
        using Users = std::unordered_map<UserId, UserState>;

        static std::vector<UserPermissionsSaveData> saveUsers(const Users &users);
        std::string getDisplayName(const UserId &userId) const;
        PermissionSet getPermissionsUnlocked(const UserId &userId) const;
        void requireCanModifyUnlocked(const UserId &actorId, const UserId &targetId) const;
        PermissionSet updatedPermissionsUnlocked(const UserId &actorId, const UserId &targetId, PermissionSet grant, PermissionSet revoke) const;
        PermissionSet presetPermissionsUnlocked(const UserId &actorId, const UserId &targetId, PermissionPreset preset) const;
        void unregisterFeatures() noexcept;

        void restoreSaveData(const std::vector<UserPermissionsSaveData> &data);
        bool setDisplayName(const UserId &userId, std::string displayName);
        void persist(const Users &candidate) const;
        void undoRegistration(const UserId &id);
        const std::filesystem::path storagePath_;
        ResourceManager &resources_;
        const UserId hostId_;
        mutable std::mutex mutex_;
        Users users_;
        std::size_t registeredFeatureCount_ = 0;
    };
}
