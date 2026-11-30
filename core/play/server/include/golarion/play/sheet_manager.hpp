#pragma once

#include "golarion/play/user_id.hpp"
#include <nlohmann/json_fwd.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <string>

namespace golarion { class CharacterSheet; }

namespace golarion::play
{
    class ServerProtocol;
    class PermissionManager;

    class SheetManager final
    {
    public:
        explicit SheetManager(const std::filesystem::path &campaignDirectory);
        ~SheetManager();
        void registerCommands(ServerProtocol &protocol, const PermissionManager &permissions);
        nlohmann::json visibleTree(const UserId &user, const PermissionManager &permissions) const;
        const std::map<std::string, std::string> &namesById() const noexcept { return index_.sheetNames; }

    private:
        enum class Kind { Sheet, Folder };
        enum class SheetAccess { Read, Write };
        static SheetAccess parseAccess(const nlohmann::json &value);
        struct Index
        {
            std::map<std::string, std::string> sheetNames, folderNames;
            std::map<std::string, std::string> parents; // Root entries have no mapping.
            std::map<std::string, std::map<UserId, SheetAccess>> assignments;
            nlohmann::json tree(const UserId *limitedTo = nullptr) const;
        };
        std::string create(Kind kind, const std::string &name, const std::string &parent);
        void remove(Kind kind, const std::string &id);
        void move(const std::string &id, const std::string &parent);
        void writeIndex(const Index &index) const;

        std::filesystem::path folder_;
        Index index_;
        std::map<std::string, std::unique_ptr<CharacterSheet>> loaded_;
    };
}
