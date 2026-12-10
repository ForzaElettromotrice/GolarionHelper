#include "golarion/play/permission_manager.hpp"
#include "golarion/play/display_name.hpp"

#include "identity_storage.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{
    constexpr std::array<std::string_view, 8> FeatureNames{
        "permissions.registerUser", "permissions.getHostId", "permissions.getPermissions", "permissions.hasPermissions",
        "permissions.getDisplayName", "permissions.setDisplayName", "permissions.undoRegistration", "permissions.containsUser"
    };

    void validateUserId(const golarion::play::UserId &userId)
    {
        if (userId.empty() || std::any_of(userId.begin(), userId.end(), [](unsigned char value) { return value <= 32 || value == 127; }))
        {
            throw std::invalid_argument("user ID must not be empty or contain ASCII whitespace/control characters");
        }
    }

}

namespace golarion::play
{
    std::vector<UserPermissionsSaveData> PermissionManager::saveUsers(const Users &users)
    {
        std::vector<UserPermissionsSaveData> result;
        result.reserve(users.size());
        for (const auto &[userId, state] : users) result.push_back({userId, state.permissions, state.displayName});
        std::sort(result.begin(), result.end(), [](const auto &left, const auto &right) { return left.userId < right.userId; });
        return result;
    }
    PermissionManager::PermissionManager(ResourceManager &resources, UserId hostId, std::filesystem::path storagePath) : storagePath_(std::move(storagePath)), resources_(resources), hostId_(std::move(hostId))
    {
        validateUserId(hostId_);
        users_.emplace(hostId_, UserState{PermissionSet::all(), {}});
        if (!storagePath_.empty())
        {
            if (std::filesystem::exists(storagePath_))
            {
                const auto data = detail::readPermissions(storagePath_);
                if (data.hostId != hostId_) throw std::invalid_argument("saved host does not match the session host");
                restoreSaveData(data.users);
            }
            else persist(users_);
        }
        try
        {
            resources_.registerFeature<RegisterUserSignature>(FeatureNames[0], [this](UserId id, std::string name) { registerUser(std::move(id), std::move(name)); });
            ++registeredFeatureCount_;
            resources_.registerFeature<GetHostIdSignature>(FeatureNames[1], [this] { return getHostId(); });
            ++registeredFeatureCount_;
            resources_.registerFeature<GetPermissionsSignature>(FeatureNames[2], [this](const UserId &userId) { return getPermissions(userId); });
            ++registeredFeatureCount_;
            resources_.registerFeature<HasPermissionsSignature>(FeatureNames[3], [this](const UserId &userId, PermissionSet required) { return hasPermissions(userId, required); });
            ++registeredFeatureCount_;
            resources_.registerFeature<GetDisplayNameSignature>(FeatureNames[4], [this](const UserId &id) { return getDisplayName(id); });
            ++registeredFeatureCount_;
            resources_.registerFeature<bool(const UserId &, std::string)>(FeatureNames[5], [this](const UserId &id, std::string name) { return setDisplayName(id, std::move(name)); });
            ++registeredFeatureCount_;
            resources_.registerFeature<void(const UserId &)>(FeatureNames[6], [this](const UserId &id) { undoRegistration(id); });
            ++registeredFeatureCount_;
            resources_.registerFeature<bool(const UserId &)>(FeatureNames[7], [this](const UserId &id) {
                const std::lock_guard lock(mutex_);
                return users_.contains(id);
            });
            ++registeredFeatureCount_;
        }
        catch (...)
        {
            unregisterFeatures();
            throw;
        }
    }

    PermissionManager::~PermissionManager() { unregisterFeatures(); }

    void PermissionManager::persist(const Users &candidate) const
    {
        if (!storagePath_.empty()) detail::writePermissions(storagePath_, {hostId_, saveUsers(candidate)});
    }

    void PermissionManager::undoRegistration(const UserId &id)
    {
        const std::lock_guard lock(mutex_);
        if (id == hostId_) throw std::invalid_argument("cannot remove the host");
        auto candidate = users_;
        if (!candidate.erase(id)) throw std::invalid_argument("unknown registration");
        persist(candidate);
        users_.swap(candidate);
    }

    void PermissionManager::registerUser(UserId userId, std::string displayName)
    {
        validateUserId(userId);
        if (!displayName.empty()) displayName = normalizeDisplayName(displayName);
        const std::lock_guard lock(mutex_);
        auto candidate = users_;
        if (!candidate.emplace(std::move(userId), UserState{permissionsForPreset(PermissionPreset::Player), std::move(displayName)}).second)
            throw std::invalid_argument("user is already registered");
        persist(candidate);
        users_.swap(candidate);
    }

    std::string PermissionManager::getDisplayName(const UserId &userId) const
    {
        const std::lock_guard lock(mutex_);
        const auto user = users_.find(userId);
        return user == users_.end() ? std::string{} : user->second.displayName;
    }

    bool PermissionManager::setDisplayName(const UserId &userId, std::string displayName)
    {
        displayName = normalizeDisplayName(displayName);
        const std::lock_guard lock(mutex_);
        if (users_.at(userId).displayName == displayName) return false;
        auto candidate = users_;
        candidate.at(userId).displayName = std::move(displayName);
        persist(candidate);
        users_.swap(candidate);
        return true;
    }

    UserId PermissionManager::getHostId() const { return hostId_; }

    PermissionSet PermissionManager::getPermissionsUnlocked(const UserId &userId) const
    {
        const auto user = users_.find(userId);
        if (user == users_.end()) throw std::invalid_argument("user is not registered: " + userId);
        return user->second.permissions;
    }

    PermissionSet PermissionManager::getPermissions(const UserId &userId) const
    {
        const std::lock_guard lock(mutex_);
        return getPermissionsUnlocked(userId);
    }


    bool PermissionManager::hasPermissions(const UserId &userId, PermissionSet required) const
    {
        const std::lock_guard lock(mutex_);
        return getPermissionsUnlocked(userId).hasAll(required);
    }

    void PermissionManager::requireCanModifyUnlocked(const UserId &actorId, const UserId &targetId) const
    {
        const auto actor = getPermissionsUnlocked(actorId);
        static_cast<void>(getPermissionsUnlocked(targetId));
        if (targetId == hostId_) throw PermissionDenied("the host permissions cannot be changed");
        if (actorId != hostId_ && (actorId == targetId || !actor.hasAll(Permission::ChangePermissions)))
        {
            throw PermissionDenied("actor cannot modify this participant's permissions");
        }
    }

    PermissionSet PermissionManager::updatePermissions(const UserId &actorId, const UserId &targetId, PermissionSet grant, PermissionSet revoke)
    {
        const std::lock_guard lock(mutex_);
        const auto replacement = updatedPermissionsUnlocked(actorId, targetId, grant, revoke);
        auto candidate = users_;
        candidate.at(targetId).permissions = replacement;
        persist(candidate);
        users_.swap(candidate);
        return replacement;
    }

    PermissionSet PermissionManager::updatedPermissionsUnlocked(const UserId &actorId, const UserId &targetId, PermissionSet grant, PermissionSet revoke) const
    {
        if (grant.hasAny(revoke)) throw std::invalid_argument("a permission cannot be granted and revoked together");
        requireCanModifyUnlocked(actorId, targetId);
        if (actorId != hostId_ && (grant | revoke).hasAny(Permission::ChangePermissions)) throw PermissionDenied("only the host can grant or revoke ChangePermissions");

        auto replacement = users_.at(targetId).permissions;
        replacement.add(grant);
        replacement.remove(revoke);
        return replacement;
    }

    PermissionSet PermissionManager::applyPreset(const UserId &actorId, const UserId &targetId, PermissionPreset preset)
    {
        const std::lock_guard lock(mutex_);
        const auto replacement = presetPermissionsUnlocked(actorId, targetId, preset);
        auto candidate = users_;
        candidate.at(targetId).permissions = replacement;
        persist(candidate);
        users_.swap(candidate);
        return replacement;
    }

    PermissionSet PermissionManager::presetPermissionsUnlocked(const UserId &actorId, const UserId &targetId, PermissionPreset preset) const
    {
        auto replacement = permissionsForPreset(preset);
        requireCanModifyUnlocked(actorId, targetId);
        const auto target = users_.at(targetId).permissions;
        if (target.hasAll(Permission::ChangePermissions)) {
            if (preset != PermissionPreset::Spectator) replacement.add(Permission::ChangePermissions);
            else if (actorId != hostId_) throw PermissionDenied("only the host can revoke ChangePermissions");
        }
        return replacement;
    }

    void PermissionManager::restoreSaveData(const std::vector<UserPermissionsSaveData> &data)
    {
        Users restored;
        for (const auto &entry : data)
        {
            validateUserId(entry.userId);
            auto name = entry.displayName.empty() ? std::string{} : normalizeDisplayName(entry.displayName);
            if (!restored.emplace(entry.userId, UserState{entry.permissions, std::move(name)}).second) throw std::invalid_argument("duplicate user ID in permission data");
        }
        const auto host = restored.find(hostId_);
        if (host != restored.end() && host->second.permissions.toMask() == 255) host->second.permissions = PermissionSet::all();
        if (host == restored.end() || host->second.permissions != PermissionSet::all()) throw std::invalid_argument("permission data must preserve this host and all its permissions");
        const std::lock_guard lock(mutex_);
        users_.swap(restored);
    }

    void PermissionManager::unregisterFeatures() noexcept
    {
        while (registeredFeatureCount_ > 0)
        {
            --registeredFeatureCount_;
            try { resources_.unregisterFeature(FeatureNames[registeredFeatureCount_]); }
            catch (...) { } // Destruction and constructor rollback must not throw.
        }
    }
}
