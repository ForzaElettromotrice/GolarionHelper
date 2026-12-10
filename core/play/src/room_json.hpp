#pragma once

#include "golarion/play/room.hpp"
#include <limits>
#include <nlohmann/json.hpp>
#include <unordered_set>

namespace golarion::play::detail
{
    inline RoomLayer readLayer(const nlohmann::json &value)
    {
        if (!value.is_number_integer() || value < 0 || value > 2) throw std::invalid_argument("Invalid room layer");
        return static_cast<RoomLayer>(value.get<int>());
    }

    inline nlohmann::json roomJson(const Room &room, bool includeMaster = true)
    {
        nlohmann::json row{{"name", room.name}, {"left", room.left}, {"right", room.right}, {"top", room.top}, {"bottom", room.bottom}};
        for (const auto &image : room.images) {
            if (!includeMaster && image.layer == RoomLayer::Master) continue;
            row["images"].push_back({{"id", image.imageId}, {"placementId", image.placementId}, {"x", image.x}, {"y", image.y},
                {"width", image.width}, {"height", image.height}, {"angle", image.angle}, {"flipped", image.flipped}, {"layer", static_cast<int>(image.layer)}});
        }
        return row;
    }

    inline Room readRoom(const nlohmann::json &row)
    {
        const auto invalid = [] { return std::invalid_argument("Invalid room data"); };
        const auto integer = [&](const char *key) {
            const auto &v = row.at(key);
            if (!v.is_number_integer() || (v.is_number_unsigned()
                ? v.get<std::uint64_t>() > std::numeric_limits<int>::max()
                : v.get<std::int64_t>() < std::numeric_limits<int>::min() || v.get<std::int64_t>() > std::numeric_limits<int>::max())) throw invalid();
            return v.get<int>();
        };
        Room room{row.at("name").get<std::string>(), integer("left"), integer("right"), integer("top"), integer("bottom")};
        if (room.name.find_first_not_of(" \t\r\n") == std::string::npos || room.left > room.right || room.top > room.bottom) throw invalid();
        std::unordered_set<std::string> placementIds;
        if (row.contains("images"))
            for (const auto &image : row.at("images").get_ref<const nlohmann::json::array_t &>()) {
                const auto placement = image.at("placementId").get<std::string>();
                if (image.at("id").get_ref<const std::string &>().empty() || placement.empty() || !placementIds.insert(placement).second) throw invalid();
                const auto x = image.at("x").get<double>(), y = image.at("y").get<double>();
                const auto width = image.at("width").get<double>(), height = image.at("height").get<double>();
                const auto angle = image.at("angle").get<double>();
                const auto flipped = image.at("flipped").get<bool>();
                if (!(angle >= 0 && angle < 360) || !room.overlapsImage(x, y, width, height, angle)) throw invalid();
                room.images.push_back({image.at("id").get<std::string>(), placement, x, y, width, height, angle, flipped, image.contains("layer") ? readLayer(image.at("layer")) : RoomLayer::Map});
            }
        return room;
    }
}
