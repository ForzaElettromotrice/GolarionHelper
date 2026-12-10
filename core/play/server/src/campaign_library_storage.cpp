#include "golarion/play/campaign_library.hpp"
#include "golarion/play/user_token.hpp"
#include "atomic_file.hpp"
#include "library_access_json.hpp"

#include <fstream>
#include <set>

namespace golarion::play
{
    namespace fs = std::filesystem;
    using Json = nlohmann::json;

    void CampaignLibrary::checkDirectory(const fs::path &directory)
    {
        const auto status = fs::symlink_status(directory);
        if (fs::exists(status) && !fs::is_directory(status)) throw std::runtime_error("Invalid campaign library directory");
    }

    fs::path CampaignLibrary::sheetPath(const std::string &id) const
    {
        validateId(id);
        if (directory_.empty()) return {};
        checkDirectory(directory_);
        return directory_ / ("sheet-" + id + ".json");
    }

    CampaignLibrary::Index CampaignLibrary::readIndex() const
    {
        if (directory_.empty()) return {};
        checkDirectory(directory_);
        const auto path = directory_ / "index.json";
        const auto status = fs::symlink_status(path);
        if (!fs::exists(status)) return {};
        if (!fs::is_regular_file(status)) throw std::runtime_error("Invalid campaign library index");
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("Cannot open campaign library index");
        const auto archive = Json::parse(file);
        Index entries;
        const auto readGroup = [&](const Json &rows, LibraryEntryKind kind)
        {
            if (!rows.is_array()) throw std::invalid_argument("Invalid campaign index entries");
            const auto parentKey = kind == LibraryEntryKind::Sheet ? "folderId" : "parentId";
            for (const auto &row : rows)
            {
                auto id = row.at("id").get<std::string>();
                Entry entry{std::nullopt, row.at("name").get<std::string>(), kind, {}};
                validateId(id);
                validateName(entry.name);
                if (kind == LibraryEntryKind::Audio) entry.audio = AudioContent{parseAudioFormat(row.at("format").get<std::string>()), {}};
                else if (row.contains("format"))
                {
                    if (kind != LibraryEntryKind::Image) throw std::invalid_argument("Only library images may specify an image format");
                    entry.image = ImageContent{parseImageFormat(row.at("format").get_ref<const std::string &>()), {}};
                    const auto path = imagePath(id, entry.image->format);
                    if (fs::is_regular_file(fs::symlink_status(path))) {
                        std::ifstream input(path, std::ios::binary);
                        const auto [width, height] = readImageSize(entry.image->format, input);
                        entry.image->pixelWidth = width;
                        entry.image->pixelHeight = height;
                    }
                }
                if (kind == LibraryEntryKind::Image && !entry.image) throw std::invalid_argument("Missing library image format");
                if (row.contains(parentKey) && !row.at(parentKey).is_null()) entry.parentId = row.at(parentKey).get<std::string>();
                if (row.contains("access"))
                {
                    const auto &grants = row.at("access");
                    if (kind == LibraryEntryKind::Folder || !grants.is_object()) throw std::invalid_argument("Invalid library file access");
                    for (const auto &[user, access] : grants.items())
                    {
                        if (user.empty()) throw std::invalid_argument("Empty assigned user ID");
                        entry.grants.emplace(user, detail::readLibraryAccess(access));
                    }
                }
                if (!entries.emplace(std::move(id), std::move(entry)).second) throw std::invalid_argument("Duplicate library entry ID");
            }
        };
        readGroup(archive.at("folders"), LibraryEntryKind::Folder);
        readGroup(archive.at("sheets"), LibraryEntryKind::Sheet);
        if (archive.contains("images")) readGroup(archive.at("images"), LibraryEntryKind::Image);
        if (archive.contains("audio")) readGroup(archive.at("audio"), LibraryEntryKind::Audio);
        // Parents may appear after their children. Validate the complete graph without recursion.
        for (const auto &[id, entry] : entries) requireFolder(entries, entry.parentId);
        std::set<std::string> verified;
        for (const auto &[id, entry] : entries)
        {
            std::set<std::string> branch;
            for (auto node = std::optional{id}; node && !verified.contains(*node); node = entries.at(*node).parentId)
                if (!branch.insert(*node).second) throw std::invalid_argument("Cyclic campaign folder index");
            verified.insert(branch.begin(), branch.end());
        }
        return entries;
    }

    void CampaignLibrary::writeIndex(const Index &next) const
    {
        if (directory_.empty()) return;
        checkDirectory(directory_);
        fs::create_directories(directory_);
        const auto path = directory_ / "index.json";
        if (fs::is_symlink(path)) throw std::runtime_error("Invalid campaign library index");
        Json archive{{"sheets", Json::array()}, {"folders", Json::array()}};
        for (const auto &[id, entry] : next)
        {
            Json row{{"id", id}, {"name", entry.name}};
            if (entry.parentId) row[entry.kind == LibraryEntryKind::Sheet ? "folderId" : "parentId"] = *entry.parentId;
            if (entry.image) row["format"] = imageFormatName(entry.image->format);
            if (entry.audio) row["format"] = audioFormatName(entry.audio->format);
            for (const auto &[user, access] : entry.grants) row["access"][user] = detail::libraryAccessName(access);
            switch (entry.kind)
            {
                case LibraryEntryKind::Sheet: archive["sheets"].push_back(std::move(row)); break;
                case LibraryEntryKind::Folder: archive["folders"].push_back(std::move(row)); break;
                case LibraryEntryKind::Audio: archive["audio"].push_back(std::move(row)); break;
                case LibraryEntryKind::Image: archive["images"].push_back(std::move(row)); break;
            }
        }
        detail::writeAtomicFile(path, archive.dump(2));
    }

    void CampaignLibrary::writeAfterRemoval(const Index &next, const std::vector<std::string> &removed) const
    {
        if (directory_.empty()) return;
        checkDirectory(directory_);
        std::vector<fs::path> files;
        for (const auto &id : removed)
        {
            const auto &entry = entries_.at(id);
            fs::path path;
            if (entry.kind == LibraryEntryKind::Sheet) path = sheetPath(id);
            else if (entry.image) path = imagePath(id, entry.image->format);
            else if (entry.audio) path = audioPath(id, entry.audio->format);
            else continue; // Folders have no payload.
            if (!fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Missing or invalid campaign library file");
            files.push_back(std::move(path));
        }
        if (files.empty()) return writeIndex(next);
        // Keep payloads recoverable until their removal from the single index commits.
        const auto staging = directory_ / (".delete-" + UserToken::generate().value());
        if (!fs::create_directory(staging)) throw std::runtime_error("Cannot stage campaign library deletion");
        std::size_t moved = 0;
        try
        {
            for (; moved < files.size(); ++moved) fs::rename(files[moved], staging / files[moved].filename());
            writeIndex(next);
        }
        catch (...)
        {
            while (moved > 0)
            {
                const auto &file = files[--moved];
                fs::rename(staging / file.filename(), file);
            }
            fs::remove(staging);
            throw;
        }
        std::error_code cleanupError;
        fs::remove_all(staging, cleanupError);
    }
}
