#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"

#include <set>
#include <stdexcept>
#include <utility>

namespace golarion::play
{
    namespace
    {
        constexpr auto listFeature = "library.list";
        constexpr auto accessFeature = "library.access";
        constexpr auto importImageFeature = "library.importImage";

        void unregisterFeature(ResourceManager &resources, const char *name) noexcept
        {
            try { resources.unregisterFeature(name); }
            catch (...) { } // Registry teardown and constructor rollback must not throw.
        }
    }

    CampaignLibrary::CampaignLibrary(ResourceManager &resources, const std::filesystem::path &campaignDirectory)
        : resources_(resources), directory_(campaignDirectory.empty() ? campaignDirectory : campaignDirectory / "sheets"), entries_(readIndex())
    {
        resources_.registerFeature<ListSignature>(listFeature, [this](const UserId &user) { return list(user); });
        bool registeredAccess = false;
        try
        {
            resources_.registerFeature<AccessSignature>(accessFeature, [this](const UserId &user, const std::string &id) { return access(user, id); });
            registeredAccess = true;
            resources_.registerFeature<ImportImageSignature>(importImageFeature, [this](const UserId &actor, std::string name, std::optional<std::string> folder, std::span<const std::uint8_t> bytes) {
                return importImage(actor, std::move(name), std::move(folder), bytes);
            });
        }
        catch (...)
        {
            if (registeredAccess) unregisterFeature(resources_, accessFeature);
            unregisterFeature(resources_, listFeature);
            throw;
        }
    }

    CampaignLibrary::~CampaignLibrary()
    {
        unregisterFeature(resources_, importImageFeature);
        unregisterFeature(resources_, accessFeature);
        unregisterFeature(resources_, listFeature);
    }

    void CampaignLibrary::validateId(const std::string &id)
    {
        if (id.empty() || id.size() > 128 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != id.npos)
            throw std::invalid_argument("Invalid library entry ID");
    }

    void CampaignLibrary::validateName(const std::string &name)
    {
        if (name.find_first_not_of(" \t\r\n") == name.npos) throw std::invalid_argument("Library entry name must not be blank");
    }

    void CampaignLibrary::requireFolder(const Index &index, const std::optional<std::string> &parentId)
    {
        if (!parentId) return;
        const auto parent = index.find(*parentId);
        if (parent == index.end() || parent->second.kind != LibraryEntryKind::Folder)
            throw std::invalid_argument("Library parent must be an existing folder");
    }

    void CampaignLibrary::commit(Index next)
    {
        writeIndex(next);
        entries_.swap(next);
    }

    void CampaignLibrary::addEntry(std::string id, LibraryEntryKind kind, std::string name, std::optional<std::string> parentId)
    {
        validateId(id);
        validateName(name);
        if (kind != LibraryEntryKind::Folder && kind != LibraryEntryKind::Sheet)
            throw std::invalid_argument("Expected a sheet or folder; media files must be imported");

        const std::lock_guard lock(mutex_);
        requireFolder(entries_, parentId);
        if (entries_.contains(id)) throw std::invalid_argument("Duplicate library entry ID");
        auto next = entries_;
        next.emplace(std::move(id), Entry{std::move(parentId), std::move(name), kind, {}});
        commit(std::move(next));
    }

    void CampaignLibrary::setAccess(const std::string &entryId, const UserId &userId, std::optional<LibraryAccess> grant)
    {
        if (grant && *grant != LibraryAccess::Read && *grant != LibraryAccess::Write) throw std::invalid_argument("Unknown library access");
        resources_.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", userId);
        const std::lock_guard lock(mutex_);
        const auto entry = entries_.find(entryId);
        if (entry == entries_.end() || entry->second.kind == LibraryEntryKind::Folder)
            throw std::invalid_argument("Access can only be assigned to an existing library file");
        auto next = entries_;
        auto &grants = next.at(entryId).grants;
        if (grant) grants.insert_or_assign(userId, *grant);
        else grants.erase(userId);
        commit(std::move(next));
    }

    void CampaignLibrary::moveEntry(const std::string &id, std::optional<std::string> parentId)
    {
        const std::lock_guard lock(mutex_);
        if (!entries_.contains(id)) throw std::invalid_argument("Unknown library entry ID");
        requireFolder(entries_, parentId);
        for (auto parent = parentId; parent; parent = entries_.at(*parent).parentId)
            if (*parent == id) throw std::invalid_argument("Cannot move a folder into itself or a descendant");
        auto next = entries_;
        next.at(id).parentId = std::move(parentId);
        commit(std::move(next));
    }

    std::vector<std::string> CampaignLibrary::removeEntry(const std::string &id)
    {
        const std::lock_guard lock(mutex_);
        const auto root = entries_.find(id);
        if (root == entries_.end()) throw std::invalid_argument("Unknown library entry ID");
        std::vector<std::string> removed{id};
        if (root->second.kind == LibraryEntryKind::Folder)
        {
            std::multimap<std::string, std::string> children;
            for (const auto &[child, entry] : entries_)
                if (entry.parentId) children.emplace(*entry.parentId, child);
            for (std::size_t i = 0; i < removed.size(); ++i)
            {
                const auto [first, last] = children.equal_range(removed[i]);
                for (auto it = first; it != last; ++it) removed.push_back(it->second);
            }
        }
        auto next = entries_;
        for (const auto &entryId : removed) next.erase(entryId);
        writeAfterRemoval(next, removed);
        entries_.swap(next);
        return removed;
    }

    std::optional<LibraryEntryKind> CampaignLibrary::kindOf(const std::string &id) const
    {
        const std::lock_guard lock(mutex_);
        const auto entry = entries_.find(id);
        if (entry == entries_.end()) return std::nullopt;
        return entry->second.kind;
    }

    bool CampaignLibrary::managesLibrary(const UserId &userId) const
    {
        return resources_.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", userId, Permission::ManageLibrary);
    }

    std::optional<LibraryAccess> CampaignLibrary::fileAccess(const Entry &entry, const UserId &userId, bool manages, bool readsAll, bool writesShared)
    {
        if (entry.kind == LibraryEntryKind::Folder) return std::nullopt;
        if (manages) return LibraryAccess::Write;
        const auto grant = entry.grants.find(userId);
        if (grant != entry.grants.end()) return writesShared ? grant->second : LibraryAccess::Read;
        if (readsAll) return LibraryAccess::Read;
        return std::nullopt;
    }

    std::optional<LibraryAccess> CampaignLibrary::access(const UserId &userId, const std::string &entryId) const
    {
        const auto flags = resources_.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", userId);
        const bool manages = flags.hasAll(Permission::ManageLibrary);
        const bool readsAll = flags.hasAll(Permission::ReadAllLibrary);
        const bool writesShared = flags.hasAll(Permission::WriteSharedSheets);
        const std::lock_guard lock(mutex_);
        const auto entry = entries_.find(entryId);
        if (entry == entries_.end()) return std::nullopt;
        return fileAccess(entry->second, userId, manages, readsAll, writesShared);
    }

    CampaignLibraryView CampaignLibrary::list(const UserId &userId, std::optional<LibraryEntryKind> fileKind) const
    {
        const auto flags = resources_.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", userId);
        const bool manages = flags.hasAll(Permission::ManageLibrary);
        const bool readsAll = flags.hasAll(Permission::ReadAllLibrary);
        const bool writesShared = flags.hasAll(Permission::WriteSharedSheets);
        const std::lock_guard lock(mutex_);
        std::set<std::string> visibleFolders;
        if (!manages && !readsAll)
        {
            for (const auto &[id, entry] : entries_)
            {
                if ((fileKind && entry.kind != *fileKind) || !fileAccess(entry, userId, false, false, writesShared)) continue;
                for (auto parent = entry.parentId; parent && visibleFolders.insert(*parent).second;)
                    parent = entries_.at(*parent).parentId;
            }
        }

        CampaignLibraryView view;
        for (const auto &[id, entry] : entries_)
        {
            if (fileKind && entry.kind != *fileKind && entry.kind != LibraryEntryKind::Folder) continue;
            const auto grant = fileAccess(entry, userId, manages, readsAll, writesShared);
            if (grant || (entry.kind == LibraryEntryKind::Folder && (manages || readsAll || visibleFolders.contains(id))))
                view.entries.push_back({id, entry.parentId, entry.name, entry.kind, grant,
                    entry.image ? entry.image->pixelWidth : 0, entry.image ? entry.image->pixelHeight : 0});
        }
        return view;
    }
}
