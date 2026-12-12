#pragma once

#include "golarion/play/campaign_library.hpp"
#include "golarion/play/room.hpp"
#include "golarion/character/character_image.hpp"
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
        void forgetEntries(const std::vector<std::string> &ids);
        std::pair<std::string, std::string> duplicateSheet(const std::string &id);
        void registerCommands(ServerProtocol &protocol, const PermissionManager &permissions);
        nlohmann::json visibleTree(const UserId &user) const;
        const std::optional<CharacterImage> &token(const std::string &sheetId);
        std::string tokenMediaId(const std::string &sheetId);
        const std::pair<std::string, TokenHealth> &tokenSummary(const std::string &sheetId);

    private:
        LibraryAccess requireAccess(const UserId &user, const std::string &id, LibraryAccess required, const PermissionManager &permissions) const;
        bool close(const std::string &id, const UserId &user);
        CharacterSheet &loadSheet(const std::string &id);
        void pruneViewers(const UserId &user, bool disconnected);

        CampaignLibrary &library_;
        std::set<std::string> changedSheets_;
        std::map<std::string, std::string> tokenMediaIds_;
        std::map<std::string, std::pair<std::string, TokenHealth>> tokenSummaries_;
        std::map<std::string, std::unique_ptr<CharacterSheet>> loaded_;
        std::map<std::string, std::set<UserId>> viewers_;
    };
}
