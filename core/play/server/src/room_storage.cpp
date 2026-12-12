#include "golarion/play/room_manager.hpp"
#include "golarion/play/campaign_library.hpp"
#include "atomic_file.hpp"
#include "room_json.hpp"

#include <algorithm>
#include <fstream>
#include <unordered_set>

namespace golarion::play
{
    RoomManager::RoomManager(const std::filesystem::path &campaignDirectory, const CampaignLibrary &library)
    {
        if (campaignDirectory.empty()) return;
        archive_ = campaignDirectory / "rooms.json";
        const auto status = std::filesystem::symlink_status(archive_);
        if (!std::filesystem::exists(status)) return;
        if (!std::filesystem::is_regular_file(status)) throw std::runtime_error("Invalid campaign rooms file");
        std::ifstream input(archive_, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot open campaign rooms file");
        const auto document = nlohmann::json::parse(input);
        if (document.at("version") != 1) throw std::invalid_argument("Unsupported campaign rooms version");
        std::vector<Room> loaded;
        std::unordered_set<std::string> names;
        std::size_t count = 0;
        for (const auto &row : document.at("rooms").get_ref<const nlohmann::json::array_t &>()) {
            auto room = detail::readRoom(row);
            if (!names.insert(room.name).second) throw std::invalid_argument("Duplicate saved room");
            std::erase_if(room.images, [&](const RoomImage &image) {
                const auto kind = library.kindOf(image.imageId);
                return kind != LibraryEntryKind::Image && kind != LibraryEntryKind::Sheet;
            });
            count += room.images.size();
            if (count > 4096) throw std::invalid_argument("Too many saved room images");
            loaded.push_back(std::move(room));
        }
        if (!names.contains("home")) throw std::invalid_argument("Missing home room");
        rooms_ = std::move(loaded);
    }

    void RoomManager::saveRooms() const
    {
        if (archive_.empty()) return;
        auto rows = nlohmann::json::array();
        for (const auto &room : rooms_) rows.push_back(detail::roomJson(room));
        detail::writeAtomicFile(archive_, nlohmann::json{{"version", 1}, {"rooms", std::move(rows)}}.dump());
    }

    void RoomManager::editRooms(const std::function<void()> &apply)
    {
        if (archive_.empty()) return apply();
        auto previous = rooms_;
        try {
            apply();
            saveRooms();
        } catch (...) {
            rooms_.swap(previous);
            throw;
        }
    }
}
