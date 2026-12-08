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

        std::optional<std::string> destination(const Json &payload, const char *key)
        {
            if (!payload.contains(key) || payload.at(key).is_null()) return std::nullopt;
            return field(payload, key);
        }
    }

    SheetManager::SheetManager(CampaignLibrary &library) : library_(library) {}
    SheetManager::~SheetManager() = default;

    Json SheetManager::visibleTree(const UserId &user) const
    {
        Json tree{{"sheets", Json::array()}, {"folders", Json::array()}};
        for (const auto &entry : library_.list(user, LibraryEntryKind::Sheet).entries)
        {
            const bool sheet = entry.kind == LibraryEntryKind::Sheet;
            Json row{{"id", entry.id}, {"name", entry.name}};
            if (entry.parentId) row[sheet ? "folderId" : "parentId"] = *entry.parentId;
            if (sheet) row["access"] = detail::libraryAccessName(entry.access.value());
            tree[sheet ? "sheets" : "folders"].push_back(std::move(row));
        }
        return tree;
    }

    LibraryAccess SheetManager::requireAccess(const UserId &user, const std::string &id, LibraryAccess required, const PermissionManager &permissions) const
    {
        const auto grant = library_.access(user, id);
        if (!grant || (required == LibraryAccess::Write && grant != LibraryAccess::Write))
        {
            // Managers may distinguish unknown IDs; other users cannot discover private sheets.
            if (!grant && permissions.hasPermission(user, Permission::ManageLibrary))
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
        if (path.empty() || !fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Missing or invalid campaign sheet file");
        return *loaded_.emplace(id, std::make_unique<CharacterSheet>(persistence::loadFromFile(path), ClassDefinitionManager::instance())).first->second;
    }

    void SheetManager::registerCommands(ServerProtocol &protocol, const PermissionManager &permissions)
    {
        protocol.setSheetListProvider([this](const UserId &user) {
            pruneViewers(user, false);
            return visibleTree(user);
        }, [this](const UserId &user) {
            pruneViewers(user, true);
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
        protocol.add_command("sheets.update", Permission::Any, [this, &permissions](const CommandContext &context, const Json &p) {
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

        // Keep the existing wire commands; all metadata mutations commit in CampaignLibrary.
        const auto treeCommand = [&protocol](const char *name, auto operation) {
            protocol.add_command(name, Permission::ManageLibrary, [&protocol, operation](const CommandContext &, const Json &p) {
                try
                {
                    auto result = operation(p);
                    protocol.publishSheetLists();
                    return result;
                }
                catch (const ProtocolError &) { throw; }
                catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
            });
        };
        const auto creation = [this](LibraryEntryKind kind, const Json &p) {
            const auto key = kind == LibraryEntryKind::Sheet ? "folderId" : "parentId";
            if (p.size() != 1u + p.contains(key)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unexpected creation fields");
            auto name = field(p, "name");
            const auto first = name.find_first_not_of(" \t\r\n");
            if (first == name.npos) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Sheet name must not be blank");
            name = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);
            return Json{{"id", create(kind, name, destination(p, key))}, {"name", name}};
        };
        const auto deletion = [this](LibraryEntryKind kind, const Json &p) {
            if (p.size() != 1) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected only an ID");
            const auto id = field(p, "id");
            for (const auto &removed : library_.removeEntry(id, kind))
            {
                loaded_.erase(removed);
                viewers_.erase(removed);
                changedSheets_.erase(removed);
            }
            return Json{{"id", id}};
        };
        treeCommand("sheets.create", [creation](const Json &p) { return creation(LibraryEntryKind::Sheet, p); });
        treeCommand("sheets.delete", [deletion](const Json &p) { return deletion(LibraryEntryKind::Sheet, p); });
        treeCommand("sheets.folders.create", [creation](const Json &p) { return creation(LibraryEntryKind::Folder, p); });
        treeCommand("sheets.folders.delete", [deletion](const Json &p) { return deletion(LibraryEntryKind::Folder, p); });
        treeCommand("sheets.move", [this](const Json &p) {
            if (p.size() != 2 || !p.contains("folderId")) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected id and folderId");
            const auto id = field(p, "id");
            if (library_.kindOf(id) == LibraryEntryKind::Image) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a sheet or folder ID");
            library_.moveEntry(id, destination(p, "folderId"));
            return Json{{"id", id}, {"folderId", p.at("folderId")}};
        });
        treeCommand("sheets.setAccess", [this](const Json &p) {
            if (p.size() != 3 || !p.contains("access")) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected id, userId and access");
            const auto id = field(p, "id");
            if (library_.kindOf(id) != LibraryEntryKind::Sheet) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Unknown sheet ID");
            const auto &level = p.at("access");
            library_.setAccess(id, field(p, "userId"), level.is_null() ? std::nullopt : std::optional{detail::readLibraryAccess(level)});
            return p;
        });
    }

    std::string SheetManager::create(LibraryEntryKind kind, const std::string &name, std::optional<std::string> parent)
    {
        if (parent && library_.kindOf(*parent) != LibraryEntryKind::Folder) throw std::invalid_argument("Unknown folder ID");
        std::string id;
        fs::path path;
        do
        {
            id = UserToken::generate().value();
            path = library_.sheetPath(id);
        } while (library_.kindOf(id) || (!path.empty() && fs::exists(fs::symlink_status(path))));

        if (kind == LibraryEntryKind::Folder)
        {
            library_.addEntry(id, kind, name, std::move(parent));
            return id;
        }
        auto sheet = std::make_unique<CharacterSheet>();
        sheet->setName(name);
        const auto cached = loaded_.emplace(id, std::move(sheet)).first;
        bool wroteFile = false;
        try
        {
            if (!path.empty())
            {
                fs::create_directories(path.parent_path());
                detail::writeAtomicFile(path, persistence::toJson(cached->second->toSaveData()));
                wroteFile = true;
            }
            library_.addEntry(id, kind, name, std::move(parent));
        }
        catch (...)
        {
            loaded_.erase(cached);
            if (wroteFile) fs::remove(path);
            throw;
        }
        return id;
    }
}
