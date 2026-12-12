#pragma once

#include <algorithm>
#include <cmath>
#include <chrono>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    enum class LayerStep { Forward, Backward };
    enum class TokenAction { Name, ShowName, ShowHealth, Linked, Heal, Damage, NonLethal };
    enum class RoomSide { Top, Right, Bottom, Left };

    enum class RoomLayer { Map = 0, Master = 1, Players = 2 };
    enum class AnnotationKind { Stroke, Text };
    struct RoomPoint { double x, y; };
    struct RoomAnnotation {
        AnnotationKind kind;
        RoomLayer layer;
        std::string color;
        std::vector<RoomPoint> points;
        std::string text;
        std::string id;
        double textSize = 0.45; // Font size in grid cells.
        double strokeWidth = 0.065; // Line width in grid cells.
        double textAspect = 1; // Text advance divided by font size.
    };

    struct TokenHealth { int maximum{}, current{}, temporary{}, nonLethal{}; };
    struct TokenDisplay {
        std::string name;
        bool showName = true, showHealth = true, linked = true;
        std::optional<TokenHealth> health;
    };
    struct RoomImage { std::string imageId, placementId; double x, y, width, height; double angle = 0; bool flipped = false; RoomLayer layer = RoomLayer::Map; std::optional<std::string> writableSheetId{}; std::optional<TokenDisplay> token{}; };

    struct Room
    {
        std::string name;
        static constexpr double cellSizeMeters = 1.5;
        int left = 0, right = 15, top = 0, bottom = 8; // Inclusive grid coordinates.

        std::vector<RoomImage> images{};
        std::vector<RoomAnnotation> annotations{};
        bool overlapsAnnotation(const RoomAnnotation &a) const
        {
            if (a.points.empty()) return false;
            auto u = a.points.front();
            if (a.kind == AnnotationKind::Text)
                return overlapsImage(u.x, u.y, a.textSize*a.textAspect, a.textSize*1.2);
            const double r = a.strokeWidth/2, l = left, t = top, b = bottom+1., h = right+1.;
            for (auto v : a.points) {
                const double dx = v.x-u.x, dy = v.y-u.y;
                // A round stroke touches the board if its centreline enters either
                // edge strip or comes within one stroke radius of a corner.
                const auto crosses = [&](double x0, double x1, double y0, double y1) {
                    double lo = 0, hi = 1;
                    const auto clip = [&](double start, double delta, double min, double max) {
                        if (!delta) return min < start && start < max;
                        double s = (min-start)/delta, e = (max-start)/delta;
                        if (s > e) std::swap(s,e);
                        lo = std::max(lo,s); hi = std::min(hi,e);
                        return lo < hi;
                    };
                    return clip(u.x,dx,x0,x1) && clip(u.y,dy,y0,y1);
                };
                if (crosses(l-r,h+r,t,b) || crosses(l,h,t-r,b+r)) return true;
                const double length2 = dx*dx+dy*dy;
                for (double x : {l,h}) for (double y : {t,b}) {
                    const double f = length2 ? std::clamp(((x-u.x)*dx+(y-u.y)*dy)/length2,0.,1.) : 0.;
                    if (std::hypot(x-u.x-f*dx,y-u.y-f*dy) < r) return true;
                }
                u = v;
            }
            return false;
        }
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
