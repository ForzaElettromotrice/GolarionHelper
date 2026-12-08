#pragma once

#include "golarion/play/campaign_library.hpp"
#include <nlohmann/json_fwd.hpp>

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>

namespace golarion { class CharacterSheet; }

namespace golarion::play
{
    class ServerProtocol;
    class PermissionManager;

    class SheetManager final
    {
    public:
        explicit SheetManager(CampaignLibrary &library);
        ~SheetManager();
        void registerCommands(ServerProtocol &protocol, const PermissionManager &permissions);
        nlohmann::json visibleTree(const UserId &user) const;

    private:
        LibraryAccess requireAccess(const UserId &user, const std::string &id, LibraryAccess required, const PermissionManager &permissions) const;
        bool close(const std::string &id, const UserId &user);
        CharacterSheet &loadSheet(const std::string &id);
        void pruneViewers(const UserId &user, bool disconnected);
        std::string create(LibraryEntryKind kind, const std::string &name, std::optional<std::string> parent);

        CampaignLibrary &library_;
        std::set<std::string> changedSheets_;
        std::map<std::string, std::unique_ptr<CharacterSheet>> loaded_;
        std::map<std::string, std::set<UserId>> viewers_;
    };
}
