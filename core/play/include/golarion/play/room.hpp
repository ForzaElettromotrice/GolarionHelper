#pragma once

#include <cmath>
#include <chrono>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    enum class LayerStep { Forward, Backward };
    enum class RoomSide { Top, Right, Bottom, Left };

    enum class RoomLayer { Map = 0, Master = 1, Players = 2 };

    struct RoomImage { std::string imageId, placementId; double x, y, width, height; double angle = 0; bool flipped = false; RoomLayer layer = RoomLayer::Map; };

    struct Room
    {
        std::string name;
        static constexpr double cellSizeMeters = 1.5;
        int left = 0, right = 15, top = 0, bottom = 8; // Inclusive grid coordinates.

        std::vector<RoomImage> images{};
        bool overlapsImage(double x, double y, double width, double height, double angle = 0) const
        {
            if (!std::isfinite(angle)) return false;
            if (angle != 0) {
                if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height))) return false;
                const double w = width / 2, h = height / 2;
                const double rw = (right + 1.0 - left) / 2, rh = (bottom + 1.0 - top) / 2;
                const double dx = (x - left) + (w - rw), dy = (y - top) + (h - rh);
                const double radians = angle * (std::numbers::pi / 180);
                const double c = angle == 90 || angle == 270 ? 0 : std::cos(radians);
                const double s = angle == 180 ? 0 : std::sin(radians);
                // Separating axes: both room axes and both image axes. Touching is not overlap.
                return std::abs(dx) < rw + w*std::abs(c) + h*std::abs(s)
                    && std::abs(dy) < rh + w*std::abs(s) + h*std::abs(c)
                    && std::abs(dx*c + dy*s) < w + rw*std::abs(c) + rh*std::abs(s)
                    && std::abs(dy*c - dx*s) < h + rw*std::abs(s) + rh*std::abs(c);
            }
            return std::isfinite(x) && std::isfinite(y) && std::isfinite(width) && std::isfinite(height)
                && width > 0 && height > 0 && x < right + 1.0 && y < bottom + 1.0
                && (x >= left || width > left - x) && (y >= top || height > top - y);
        }
        void expand(RoomSide side, int count);
    };
}
