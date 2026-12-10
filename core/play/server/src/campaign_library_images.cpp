#include "golarion/play/campaign_library.hpp"
#include "golarion/play/permission_error.hpp"
#include "golarion/play/user_token.hpp"
#include "atomic_file.hpp"
#include "golarion/play/permission_manager.hpp"
#include "golarion/play/resource_manager.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include "image_transfer.hpp"
#include <stdexcept>
#include <utility>

namespace golarion::play
{
    namespace fs = std::filesystem;

    CampaignLibrary::ImageChunk CampaignLibrary::readMediaChunk(const std::string &id, std::size_t offset, LibraryEntryKind kind) const
    {
        const std::lock_guard lock(mutex_);
        const auto it = entries_.find(id);
        if (it == entries_.end() || it->second.kind != kind || (kind != LibraryEntryKind::Image && kind != LibraryEntryKind::Audio))
            throw std::invalid_argument("Unknown media file");
        const auto &entry = it->second;
        const auto &memory = entry.audio ? entry.audio->memoryBytes : entry.image->memoryBytes;
        const auto path = entry.audio ? audioPath(id, entry.audio->format) : imagePath(id, entry.image->format);
        if (!path.empty() && !fs::is_regular_file(fs::symlink_status(path))) throw std::runtime_error("Missing image");
        const auto size = path.empty() ? memory->size() : fs::file_size(path);
        if (size > MaximumImageBytes || offset >= size) throw std::invalid_argument("Invalid image range");
        const auto count = std::min<std::size_t>(detail::ImageChunkBytes, size - offset);
        if (path.empty()) return {std::string(reinterpret_cast<const char *>(memory->data()+offset), count), size_t(size)};
        std::ifstream input(path, std::ios::binary);
        std::string bytes(count, '\0');
        if (!input.seekg(offset).read(bytes.data(), count)) throw std::runtime_error("Cannot read image");
        return {std::move(bytes), size_t(size)};
    }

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

    std::pair<unsigned, unsigned> CampaignLibrary::readImageSize(ImageFormat format, std::istream &input)
    {
        const auto byte = [&]() -> unsigned {
            const int v = input.get();
            if (v == std::char_traits<char>::eof()) throw std::invalid_argument("Incomplete image header");
            return static_cast<unsigned>(v);
        };
        const auto word = [&](int bytes, bool littleEndian) {
            unsigned value = 0;
            for (int i = 0; i < bytes; ++i) value |= byte() << (8 * (littleEndian ? i : bytes - 1 - i));
            return value;
        };
        switch (format) {
            case ImageFormat::Png:
                input.seekg(16); return {word(4, false), word(4, false)};
            case ImageFormat::Gif:
                input.seekg(6); return {word(2, true), word(2, true)};
            case ImageFormat::WebP: {
                input.seekg(15);
                const auto kind = byte();
                if (kind == 'X') { input.seekg(24); return {word(3, true) + 1, word(3, true) + 1}; }
                if (kind == 'L') {
                    input.seekg(21);
                    const auto packed = word(4, true);
                    return {(packed & 0x3fff) + 1, ((packed >> 14) & 0x3fff) + 1};
                }
                input.seekg(26); return {word(2, true) & 0x3fff, word(2, true) & 0x3fff};
            }
            case ImageFormat::Jpeg:
                input.seekg(2);
                while (byte() == 0xff) {
                    auto marker = byte();
                    while (marker == 0xff) marker = byte();
                    if (marker == 0xda || marker == 0xd9) break;
                    if (marker == 1 || (marker >= 0xd0 && marker <= 0xd7)) continue;
                    const auto length = word(2, false);
                    if (length < 2) break;
                    if (marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc) {
                        if (length < 8) break;
                        byte();
                        const auto height = word(2, false);
                        return {word(2, false), height};
                    }
                    input.seekg(length - 2, std::ios::cur);
                }
        }
        throw std::invalid_argument("Missing image dimensions");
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
        return importMedia(actor, std::move(name), std::move(folderId), bytes, LibraryEntryKind::Image);
    }

    std::string CampaignLibrary::importAudio(const UserId &actor, std::string name, std::optional<std::string> folderId, std::span<const std::uint8_t> bytes)
    {
        return importMedia(actor, std::move(name), std::move(folderId), bytes, LibraryEntryKind::Audio);
    }

    std::string CampaignLibrary::importMedia(const UserId &actor, std::string name, std::optional<std::string> folderId, std::span<const std::uint8_t> bytes, LibraryEntryKind kind)
    {
        const bool audio = kind == LibraryEntryKind::Audio;
        const bool manager = managesLibrary(actor);
        if (!resources_.invoke<PermissionManager::HasPermissionsSignature>("permissions.hasPermissions", actor, audio ? Permission::ImportAudio : Permission::ImportImages))
            throw PermissionDenied("Media import permission required");
        if (!manager && folderId)
        {
            const auto view = list(actor);
            if (!std::ranges::any_of(view.entries, [&](const auto &row) { return row.kind == LibraryEntryKind::Folder && row.id == *folderId; }))
                throw PermissionDenied("Destination folder is not visible");
        }
        validateName(name);
        if (bytes.empty() || bytes.size() > MaximumImageBytes) throw std::invalid_argument("Invalid library media size");
        const std::string_view data(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        Entry entry{std::move(folderId), std::move(name), kind, {}};
        if (audio) entry.audio = AudioContent{detectAudioFormat(data), {}};
        else {
            const auto format = detectImageFormat(data);
            std::istringstream input{std::string(data), std::ios::binary};
            const auto [width, height] = readImageSize(format, input);
            if (!width || !height) throw std::invalid_argument("Invalid image dimensions");
            entry.image = ImageContent{format, {}, width, height};
        }

        const std::lock_guard lock(mutex_);
        requireFolder(entries_, entry.parentId);
        std::string id;
        fs::path path;
        do
        {
            id = UserToken::generate().value();
            path = audio ? audioPath(id, entry.audio->format) : imagePath(id, entry.image->format);
        } while (entries_.contains(id) || (!path.empty() && fs::exists(fs::symlink_status(path))));

        auto next = entries_;
        if (path.empty()) (audio ? entry.audio->memoryBytes : entry.image->memoryBytes) = std::make_shared<const std::vector<std::uint8_t>>(bytes.begin(), bytes.end());
        next.emplace(id, std::move(entry));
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
