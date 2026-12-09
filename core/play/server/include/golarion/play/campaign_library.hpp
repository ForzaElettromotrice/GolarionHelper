#pragma once

#include "golarion/play/user_id.hpp"
#include "golarion/play/library_create_kind.hpp"
#include "golarion/play/library_access.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace golarion::play
{
    class ResourceManager;
    class ServerProtocol;

    enum class LibraryEntryKind { Folder, Sheet, Image };

    struct LibraryEntryView
    {
        std::string id;
        std::optional<std::string> parentId;
        std::string name;
        LibraryEntryKind kind;
        std::optional<LibraryAccess> access; // File access; folders only describe the path.
        bool operator==(const LibraryEntryView &) const = default;
    };

    struct CampaignLibraryView
    {
        std::vector<LibraryEntryView> entries;
        bool operator==(const CampaignLibraryView &) const = default;
    };

    class CampaignLibrary final
    {
    public:
        using ListSignature = CampaignLibraryView(const UserId &);
        using AccessSignature = std::optional<LibraryAccess>(const UserId &, const std::string &);
        using ImportImageSignature = std::string(const UserId &, std::string, std::optional<std::string>, std::span<const std::uint8_t>);
        static constexpr std::size_t MaximumImageBytes = 64 * 1024 * 1024;

        explicit CampaignLibrary(ResourceManager &resources, const std::filesystem::path &campaignDirectory = {});
        ~CampaignLibrary();
        CampaignLibrary(const CampaignLibrary &) = delete;
        CampaignLibrary &operator=(const CampaignLibrary &) = delete;

        void registerCommands(ServerProtocol &protocol, std::function<void(const std::vector<std::string> &)> onRemoved);
        std::string entryName(const std::string &id) const;
        void discardUpload(const UserId &user);

        // Trusted server-side operations, not network commands.
        void addEntry(std::string id, LibraryEntryKind kind, std::string name, std::optional<std::string> parentId = std::nullopt);
        std::string importImage(const UserId &actor, std::string name, std::optional<std::string> folderId, std::span<const std::uint8_t> bytes);
        void setAccess(const std::string &entryId, const UserId &userId, std::optional<LibraryAccess> grant);
        void moveEntry(const std::string &id, std::optional<std::string> parentId);
        std::vector<std::string> removeEntry(const std::string &id);
        std::optional<LibraryEntryKind> kindOf(const std::string &id) const;
        std::filesystem::path sheetPath(const std::string &id) const; // Empty for an in-memory campaign.
        CampaignLibraryView list(const UserId &userId, std::optional<LibraryEntryKind> fileKind = std::nullopt) const;
        std::optional<LibraryAccess> access(const UserId &userId, const std::string &entryId) const;

    private:
        void registerImageCommand(ServerProtocol &protocol);
        std::string create(LibraryCreateKind kind, const std::string &name, std::optional<std::string> parent);
        enum class ImageFormat { Png, Jpeg, WebP, Gif };
        struct ImageContent
        {
            ImageFormat format;
            std::shared_ptr<const std::vector<std::uint8_t>> memoryBytes; // Only for campaigns without an archive.
        };
        struct Entry
        {
            std::optional<std::string> parentId;
            std::string name;
            LibraryEntryKind kind;
            std::map<UserId, LibraryAccess> grants;
            std::optional<ImageContent> image = std::nullopt;
        };

        using Index = std::map<std::string, Entry>;
        static void validateId(const std::string &id);
        static void validateName(const std::string &name);
        static void requireFolder(const Index &index, const std::optional<std::string> &parentId);
        static void checkDirectory(const std::filesystem::path &directory);
        static const char *imageFormatName(ImageFormat format);
        static ImageFormat parseImageFormat(std::string_view name);
        static ImageFormat detectImageFormat(std::string_view data);
        std::filesystem::path imagePath(const std::string &id, ImageFormat format) const;
        Index readIndex() const;
        void writeIndex(const Index &next) const;
        void writeAfterRemoval(const Index &next, const std::vector<std::string> &removed) const;
        void commit(Index next);
        static std::optional<LibraryAccess> fileAccess(const Entry &entry, const UserId &userId, bool manages);
        bool managesLibrary(const UserId &userId) const;

        ResourceManager &resources_;
        std::filesystem::path directory_;
        mutable std::mutex mutex_;
        Index entries_;
        struct Upload { std::string token, name; std::optional<std::string> folder; std::vector<std::uint8_t> bytes; };
        std::map<UserId, Upload> uploads_; // Serialized by server protocol dispatch.
    };
}
