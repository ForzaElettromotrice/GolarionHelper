#include "golarion/play/campaign_library.hpp"
#include "golarion/play/server_protocol.hpp"
#include "golarion/play/user_token.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/persistence/json.hpp"
#include "atomic_file.hpp"
#include "library_create_kind_json.hpp"
#include "library_access_json.hpp"

namespace golarion::play
{
    using Json = nlohmann::json;
    namespace fs = std::filesystem;

    std::string CampaignLibrary::entryName(const std::string &id) const
    {
        const std::lock_guard lock(mutex_);
        return entries_.at(id).name;
    }

    std::string CampaignLibrary::create(LibraryCreateKind kind, const std::string &name, std::optional<std::string> parent)
    {
        const std::lock_guard lock(mutex_);
        requireFolder(entries_, parent);
        std::string id;
        fs::path path;
        do
        {
            id = UserToken::generate().value();
            path = sheetPath(id);
        } while (entries_.contains(id) || (!path.empty() && fs::exists(fs::symlink_status(path))));

        const bool sheet = kind == LibraryCreateKind::Sheet;
        auto next = entries_;
        next.emplace(id, Entry{std::move(parent), name, sheet ? LibraryEntryKind::Sheet : LibraryEntryKind::Folder, {}});
        const bool writeSheet = sheet && !path.empty();
        if (writeSheet)
        {
            CharacterSheet document;
            document.setName(name);
            fs::create_directories(path.parent_path());
            detail::writeAtomicFile(path, persistence::toJson(document.toSaveData()));
        }
        try { commit(std::move(next)); }
        catch (...) { if (writeSheet) fs::remove(path); throw; }
        return id;
    }

    void CampaignLibrary::registerCommands(ServerProtocol &protocol, std::function<void(const std::vector<std::string> &)> onRemoved)
    {
        registerImportCommand(protocol, LibraryEntryKind::Image);
        registerImportCommand(protocol, LibraryEntryKind::Audio);
        protocol.add_command("library.delete", Permission::ManageLibrary, [this, &protocol, onRemoved = std::move(onRemoved)](const CommandContext &, const Json &p) {
            if (p.size() != 1 || !p.contains("id") || !p.at("id").is_string())
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected a library entry ID");
            try { onRemoved(removeEntry(p.at("id").get_ref<const std::string &>())); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
            protocol.publishSheetLists();
            return p;
        });
        protocol.add_command("library.setAccess", Permission::ManageLibrary, [this, &protocol](const CommandContext &, const Json &p) {
            try
            {
                if (p.size() != 3) throw std::invalid_argument("Expected id, userId and access");
                const auto &level = p.at("access");
                setAccess(p.at("id").get_ref<const std::string &>(), p.at("userId").get_ref<const std::string &>(),
                    level.is_null() ? std::nullopt : std::optional{detail::readLibraryAccess(level)});
                protocol.publishSheetLists();
                return p;
            }
            catch (const Json::exception &) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid library access fields"); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
        });
        protocol.add_command("library.move", Permission::ManageLibrary, [this, &protocol](const CommandContext &, const Json &p) {
            if (p.size() != 2 || !p.contains("id") || !p.at("id").is_string() || !p.contains("parentId") ||
                !(p.at("parentId").is_null() || p.at("parentId").is_string()))
                throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Expected id and a nullable parentId");
            std::optional<std::string> parent;
            if (!p.at("parentId").is_null()) parent = p.at("parentId").get<std::string>();
            try { moveEntry(p.at("id").get_ref<const std::string &>(), std::move(parent)); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
            protocol.publishSheetLists();
            return p;
        });
        protocol.add_command("library.create", Permission::ManageLibrary, [this, &protocol](const CommandContext &, const Json &p) {
            try
            {
                if (p.size() != 2u + p.contains("parentId")) throw std::invalid_argument("Unexpected library creation fields");
                const auto kind = detail::parseCreateKind(p.at("kind").get_ref<const std::string &>());
                auto name = p.at("name").get<std::string>();
                validateName(name);
                const auto first = name.find_first_not_of(" \t\r\n");
                name = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);
                std::optional<std::string> parent;
                if (p.contains("parentId") && !p.at("parentId").is_null()) parent = p.at("parentId").get<std::string>();
                auto id = create(kind, name, std::move(parent));
                protocol.publishSheetLists();
                return Json{{"id", std::move(id)}, {"name", std::move(name)}};
            }
            catch (const Json::exception &) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid library creation fields"); }
            catch (const std::invalid_argument &e) { throw ProtocolError(ProtocolErrorCode::InvalidRequest, e.what()); }
        });
    }
}
