#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_error.hpp"
#include "golarion/play/user_token.hpp"
#include "atomic_file.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace golarion::play
{
    namespace fs = std::filesystem;

    const char *CampaignLibrary::imageFormatName(ImageFormat format)
    {
        switch (format)
        {
            case ImageFormat::Png: return "png";
            case ImageFormat::Jpeg: return "jpeg";
            case ImageFormat::WebP: return "webp";
            case ImageFormat::Gif: return "gif";
        }
        throw std::invalid_argument("Unknown library image format");
    }

    CampaignLibrary::ImageFormat CampaignLibrary::parseImageFormat(std::string_view name)
    {
        for (const auto format : {ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::WebP, ImageFormat::Gif})
            if (name == imageFormatName(format)) return format;
        throw std::invalid_argument("Unknown library image format");
    }

    CampaignLibrary::ImageFormat CampaignLibrary::detectImageFormat(std::string_view data)
    {
        // Recognize the container, without decoding pixels or relying on the display name.
        using namespace std::string_view_literals;
        if (data.size() >= 33 && data.starts_with("\x89PNG\r\n\x1a\n\0\0\0\rIHDR"sv)) return ImageFormat::Png;
        if (data.size() >= 4 && data.starts_with("\xff\xd8\xff"sv)) return ImageFormat::Jpeg;
        if (data.size() >= 14 && (data.starts_with("GIF87a") || data.starts_with("GIF89a"))) return ImageFormat::Gif;
        if (data.size() >= 20 && data.starts_with("RIFF") && data.substr(8, 4) == "WEBP")
        {
            const auto chunk = data.substr(12, 4);
            if (chunk == "VP8 " || chunk == "VP8L" || chunk == "VP8X") return ImageFormat::WebP;
        }
        throw std::invalid_argument("Expected a PNG, JPEG, WebP or GIF image");
    }

    fs::path CampaignLibrary::imagePath(const std::string &id, ImageFormat format) const
    {
        validateId(id);
        if (directory_.empty()) return {};
        const auto images = directory_.parent_path() / "images";
        checkDirectory(images);
        return images / (id + "." + imageFormatName(format));
    }

    std::string CampaignLibrary::importImage(const UserId &actor, std::string name, std::optional<std::string> folderId, std::span<const std::uint8_t> bytes)
    {
        if (!resources_.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", actor, Permission::ImportImages))
            throw PermissionDenied("Image import permission required");
        const bool manager = managesLibrary(actor);
        if (!manager && folderId)
        {
            const auto view = list(actor);
            if (!std::ranges::any_of(view.entries, [&](const auto &row) { return row.kind == LibraryEntryKind::Folder && row.id == *folderId; }))
                throw PermissionDenied("Destination folder is not visible");
        }
        validateName(name);
        if (bytes.empty() || bytes.size() > MaximumImageBytes) throw std::invalid_argument("Invalid library image size");
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        const auto format = detectImageFormat(data);

        const std::lock_guard lock(mutex_);
        requireFolder(entries_, folderId);
        std::string id;
        fs::path path;
        do
        {
            id = UserToken::generate().value();
            path = imagePath(id, format);
        } while (entries_.contains(id) || (!path.empty() && fs::exists(fs::symlink_status(path))));

        auto next = entries_;
        ImageContent content{format, {}};
        if (path.empty()) content.memoryBytes = std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(), bytes.end());
        next.emplace(id, Entry{std::move(folderId), std::move(name), LibraryEntryKind::Image, {}, std::move(content)});
        if (!manager) next.at(id).grants.emplace(actor, LibraryAccess::Write);
        if (!path.empty())
        {
            fs::create_directories(path.parent_path());
            detail::writeAtomicFile(path, data);
        }
        try { commit(std::move(next)); }
        catch (...)
        {
            if (!path.empty()) fs::remove(path);
            throw;
        }
        return id;
    }
}
