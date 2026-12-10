#include "golarion/play/client_room_manager.hpp"
#include "golarion/play/user_token.hpp"
#include "image_transfer.hpp"
#include "media_download.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

namespace golarion::play
{
    namespace fs = std::filesystem;
    namespace
    {
        struct CachedMedia
        {
            fs::path directory, file;
            ~CachedMedia() {
                std::error_code ignored;
                fs::remove(file, ignored);
                fs::remove(directory, ignored);
            }
        };

        std::shared_ptr<const fs::path> newCacheFile()
        {
            auto image = std::make_shared<CachedMedia>();
            const auto directory = fs::temp_directory_path() / ("golarion-room-" + UserToken::generate().value());
            if (!fs::create_directory(directory)) throw std::runtime_error("Cannot create media cache");
            image->directory = directory;
            fs::permissions(directory, fs::perms::owner_all, fs::perm_options::replace);
            image->file = directory / "media";
            return {image, &image->file};
        }
    }

    bool detail::appendMediaChunk(const nlohmann::json *result, std::shared_ptr<const fs::path> &file, std::size_t &offset, std::size_t &total)
    {
        if (!result) throw std::runtime_error("Image request rejected");
        const auto &size = result->at("total");
        if (!size.is_number_unsigned() || size == 0 || size > detail::ImageLimitBytes ||
            (offset && size != total)) throw std::invalid_argument("Invalid image size");
        total = size.get<std::size_t>();
        const auto &hex = result->at("data").get_ref<const std::string &>();
        if (hex.size() != 2 * std::min(detail::ImageChunkBytes, total - offset))
            throw std::invalid_argument("Invalid image chunk size");
        const auto digit = [](char c) {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            throw std::invalid_argument("Invalid image chunk encoding");
        };
        std::string bytes(hex.size()/2, '\0');
        for (std::size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = static_cast<char>((digit(hex[2*i]) << 4) | digit(hex[2*i+1]));
        if (!file) file = newCacheFile();
        std::ofstream out(*file, std::ios::binary | std::ios::app);
        out.write(bytes.data(), bytes.size());
        out.close();
        if (!out) throw std::runtime_error("Cannot write media cache");
        offset += bytes.size();
        return offset == total;
    }

    std::optional<nlohmann::json> ClientRoomManager::nextMediaRequest()
    {
        if (!view_) return {};
        for (const auto &room : view_->rooms) {
            if (download_) break;
            for (const auto &image : room.images)
                if (!view_->imageFiles.contains(image.imageId) && !view_->unavailableImages.contains(image.imageId)) {
                    download_ = Download{room.name, image.imageId, {}};
                    break;
                }
        }
        if (!download_) return {};
        return nlohmann::json{{"room", download_->room}, {"id", download_->id}, {"offset", download_->offset}};
    }

    bool ClientRoomManager::acceptMediaReply(const nlohmann::json *result)
    {
        if (!download_) return false; // The placement disappeared while this request was in flight.
        auto &d = *download_;
        try {
            if (!detail::appendMediaChunk(result,d.file,d.offset,d.total)) return false;
        } catch (const std::exception &) {
            auto next = std::make_shared<SessionRoomList>(*view_);
            next->unavailableImages.insert(d.id);
            view_ = std::move(next);
            download_.reset();
            return true;
        }
        auto next = std::make_shared<SessionRoomList>(*view_);
        next->imageFiles.emplace(d.id, std::move(d.file));
        view_ = std::move(next);
        download_.reset();
        return true;
    }
}
