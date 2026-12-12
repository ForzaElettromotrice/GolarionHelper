#include "golarion/play/sheet_manager.hpp"
#include "atomic_file.hpp"
#include "library_access_json.hpp"
#include "sheet_actions.hpp"
#include "protocol.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/persistence/json.hpp"
#include "golarion/play/server_protocol.hpp"
#include "golarion/play/user_token.hpp"

#include <filesystem>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace golarion::play
{
    namespace fs = std::filesystem;
    using Json = nlohmann::json;

    namespace
    {
        std::string field(const Json &payload, const char *key)
        {
            if (!payload.contains(key) || !payload.at(key).is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a string field");
            return payload.at(key).get<std::string>();
        }

    }

    SheetManager::SheetManager(CampaignLibrary &library) : library_(library) {}
    SheetManager::~SheetManager() = default;

    std::pair<std::string, std::string> SheetManager::duplicateSheet(const std::string &id)
    {
        if (library_.kindOf(id) != LibraryEntryKind::Sheet) throw std::invalid_argument("Expected a sheet");
        auto copy = std::make_unique<CharacterSheet>(loadSheet(id).toSaveData(), ClassDefinitionManager::instance());
        auto entry = library_.duplicateSheet(id, *copy);
        if (library_.sheetPath(entry.first).empty()) loaded_.emplace(entry.first, std::move(copy));
        return entry;
    }

    Json SheetManager::visibleTree(const UserId &user) const
    {
        Json tree{{"sheets", Json::array()}, {"folders", Json::array()}};
        for (const auto &entry : library_.list(user).entries)
        {
            const bool sheet = entry.kind == LibraryEntryKind::Sheet;
            Json row{{"id", entry.id}, {"name", entry.name}};
            const bool image = entry.kind == LibraryEntryKind::Image;
            const bool audio = entry.kind == LibraryEntryKind::Audio;
            if (image && entry.pixelWidth && entry.pixelHeight) {
                row["pixelWidth"] = entry.pixelWidth;
                row["pixelHeight"] = entry.pixelHeight;
            }
            if (entry.parentId) row[sheet || image || audio ? "folderId" : "parentId"] = *entry.parentId;
            if (sheet || image || audio) row["access"] = detail::libraryAccessName(entry.access.value());
            tree[audio ? "audio" : image ? "images" : sheet ? "sheets" : "folders"].push_back(std::move(row));
        }
        return tree;
    }

    LibraryAccess SheetManager::requireAccess(const UserId &user, const std::string &id, LibraryAccess required, const PermissionManager &permissions) const
    {
        const auto grant = library_.access(user, id);
        if (!grant || (required == LibraryAccess::Write && grant != LibraryAccess::Write))
        {
            // Managers may distinguish unknown IDs; other users cannot discover private sheets.
            if (!grant && permissions.hasPermissions(user, Permission::ManageLibrary))
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown campaign sheet ID");
            throw ProtocolError(ProtocolErrorCode::Forbidden, required == LibraryAccess::Write ? "Sheet write access required" : "Sheet access denied");
        }
        if (library_.kindOf(id) != LibraryEntryKind::Sheet) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown campaign sheet ID");
        return *grant;
    }

    bool SheetManager::close(const std::string &id, const UserId &user)
    {
        const auto viewers = viewers_.find(id);
        if (viewers == viewers_.end() || !viewers->second.erase(user)) return false;
        if (viewers->second.empty()) viewers_.erase(viewers);
        return true;
    }

    void SheetManager::pruneViewers(const UserId &user, bool disconnected)
    {
        for (auto it = viewers_.begin(); it != viewers_.end();)
        {
            if (it->second.contains(user) && (disconnected || !library_.access(user, it->first))) it->second.erase(user);
            if (it->second.empty()) it = viewers_.erase(it);
            else ++it;
        }
    }

    CharacterSheet &SheetManager::loadSheet(const std::string &id)
    {
        if (const auto it = loaded_.find(id); it != loaded_.end()) return *it->second;
        const auto path = library_.sheetPath(id);
        if (path.empty())
        {
            auto sheet = std::make_unique<CharacterSheet>();
            sheet->setName(library_.entryName(id));
            return *loaded_.emplace(id, std::move(sheet)).first->second;
        }
        if (!fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Missing or invalid campaign sheet file");
        return *loaded_.emplace(id, std::make_unique<CharacterSheet>(persistence::loadFromFile(path), ClassDefinitionManager::instance())).first->second;
    }

    const std::optional<CharacterImage> &SheetManager::token(const std::string &sheetId) { return loadSheet(sheetId).token(); }

    std::string SheetManager::tokenMediaId(const std::string &sheetId)
    {
        auto &key = tokenMediaIds_[sheetId];
        if (key.empty()) key = "token:" + UserToken::generate().value();
        return key;
    }

    const std::pair<std::string, TokenHealth> &SheetManager::tokenSummary(const std::string &sheetId)
    {
        if (const auto it = tokenSummaries_.find(sheetId); it != tokenSummaries_.end()) return it->second;
        const auto view = loadSheet(sheetId).toView();
        const auto &h = view.hitPoints;
        return tokenSummaries_.emplace(sheetId, std::make_pair(view.identity.name.empty() ? library_.entryName(sheetId) : view.identity.name,
            TokenHealth{h.max, h.current, h.temporary.total, h.nonLethal})).first->second;
    }

    void SheetManager::forgetEntries(const std::vector<std::string> &ids)
    {
        for (const auto &id : ids)
        {
            loaded_.erase(id);
            tokenSummaries_.erase(id);
            tokenMediaIds_.erase(id);
            viewers_.erase(id);
            changedSheets_.erase(id);
        }
    }

    void SheetManager::registerCommands(ServerProtocol &protocol, const PermissionManager &permissions)
    {
        protocol.setSheetListProvider([this](const UserId &user) {
            pruneViewers(user, false);
            return visibleTree(user);
        }, [this](const UserId &user) {
            pruneViewers(user, true);
            library_.discardUpload(user);
        }, [this, &protocol] {
            for (const auto &id : changedSheets_)
            {
                const auto viewers = viewers_.find(id);
                if (viewers == viewers_.end() || !loaded_.contains(id)) continue;
                Json snapshot{{"id", id}, {"sheet", Json::parse(persistence::toJson(loaded_.at(id)->toSaveData()))}};
                for (const auto &user : viewers->second)
                    if (library_.access(user, id)) protocol.sendEvent(user, "sheets.updated", snapshot);
            }
            changedSheets_.clear();
        });
        protocol.add_command("sheets.update", Permission::Any, [this, &permissions, &protocol](const CommandContext &context, const Json &p) {
            if (p.size() != 2 || !p.contains("changes")) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected id and changes");
            const auto id = field(p, "id");
            requireAccess(context.userId.value(), id, LibraryAccess::Write, permissions);
            const auto before = loadSheet(id).toSaveData();
            auto next = std::make_unique<CharacterSheet>(before, ClassDefinitionManager::instance());
            Json reply{{"id", id}, {"results", detail::applySheetChanges(*next, p.at("changes"))}};
            // A confirmed batch must fit in the caller's reply, including the frame envelope.
            detail::encodeMessage({"request.accepted", std::string(128, '\\'), {{"result", reply}}});
            const auto document = persistence::toJson(next->toSaveData());
            if (document != persistence::toJson(before))
            {
                // Never commit a snapshot that clients cannot receive or reopen.
                const Json result{{"id", id}, {"access", "write"}, {"sheet", Json::parse(document)}};
                detail::encodeMessage({"request.accepted", std::string(128, '\\'), {{"result", result}}});
                const auto path = library_.sheetPath(id);
                if (!path.empty()) detail::writeAtomicFile(path, document);
                loaded_.at(id).swap(next);
                changedSheets_.insert(id);
                const bool tokenChanged = before.token != loaded_.at(id)->token();
                if (tokenChanged) tokenMediaIds_.erase(id);
                if (tokenSummaries_.erase(id) || tokenChanged) {
                    protocol.publishRoomLists();
                }
            }
            return reply;
        });
        protocol.add_command("sheets.open", Permission::Any, [this, &permissions](const CommandContext &context, const Json &p) {
            if (p.size() != 1) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected only a sheet ID");
            const auto id = field(p, "id");
            const auto &user = context.userId.value();
            const auto access = requireAccess(user, id, LibraryAccess::Read, permissions);
            Json result{{"id", id}, {"access", detail::libraryAccessName(access)},
                        {"sheet", Json::parse(persistence::toJson(loadSheet(id).toSaveData()))}};
            viewers_[id].insert(user);
            return result;
        });
        protocol.add_command("sheets.close", Permission::Any, [this](const CommandContext &context, const Json &p) {
            if (p.size() != 1) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected only a sheet ID");
            const auto id = field(p, "id");
            return Json{{"id", id}, {"closed", close(id, context.userId.value())}};
        });

    }

}
