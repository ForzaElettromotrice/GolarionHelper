#pragma once

#include "golarion/play/room.hpp"
#include <limits>
#include <nlohmann/json.hpp>
#include <unordered_set>

namespace golarion::play::detail
{
    constexpr const char *tokenActionName(TokenAction action)
    {
        switch (action) {
            case TokenAction::Name: return "name";
            case TokenAction::ShowName: return "showName";
            case TokenAction::ShowHealth: return "showHealth";
            case TokenAction::Linked: return "linked";
            case TokenAction::Heal: return "heal";
            case TokenAction::Damage: return "damage";
            case TokenAction::NonLethal: return "nonLethal";
        }
        throw std::invalid_argument("Unknown token action");
    }
    inline RoomLayer readLayer(const nlohmann::json &value)
    {
        if (!value.is_number_integer() || value < 0 || value > 2) throw std::invalid_argument("Invalid room layer");
        return static_cast<RoomLayer>(value.get<int>());
    }

    inline nlohmann::json annotationJson(const RoomAnnotation &a)
    {
        nlohmann::json points = nlohmann::json::array();
        for (auto p : a.points) points.push_back({p.x, p.y});
        nlohmann::json result{{"kind", a.kind == AnnotationKind::Stroke ? "stroke" : "text"}, {"layer", static_cast<int>(a.layer)}, {"color", a.color},
                {"points", std::move(points)}, {"text", a.text}, {"id", a.id}};
        if (a.kind == AnnotationKind::Text) {
            result["size"] = a.textSize;
            result["aspect"] = a.textAspect;
        }
        else result["width"] = a.strokeWidth;
        return result;
    }

    inline RoomAnnotation readAnnotation(const nlohmann::json &j, const Room &room)
    {
        const auto invalid = [] { return std::invalid_argument("Invalid room annotation"); };
        const auto &k = j.at("kind");
        if (k != "stroke" && k != "text") throw invalid();
        RoomAnnotation a{k == "text" ? AnnotationKind::Text : AnnotationKind::Stroke, readLayer(j.at("layer")), j.at("color"), {}, j.at("text"), j.at("id")};
        const auto &points = j.at("points");
        if (a.kind == AnnotationKind::Text) {
            a.textSize = j.value("size", a.textSize);
            a.textAspect = j.value("aspect", std::max(1., a.text.size()*0.55));
            if (!(a.textAspect > 0 && a.textAspect <= 4096)) throw invalid();
            if (!std::isfinite(a.textSize) || a.textSize < 0.1 || a.textSize > 8) throw invalid();
        } else {
            a.strokeWidth = j.value("width", a.strokeWidth);
            if (!std::isfinite(a.strokeWidth) || a.strokeWidth < 0.005 || a.strokeWidth > 8) throw invalid();
        }
        if (a.color.size() != 7 || a.color.front() != '#' || a.color.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos ||
            !points.is_array() || points.empty() || points.size() > 2048 || a.text.size() > 1024 ||
            (a.kind == AnnotationKind::Text ? points.size() != 1 || a.text.find_first_not_of(" \t\r\n") == a.text.npos : !a.text.empty())) throw invalid();
        for (const auto &p : points) {
            if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) throw invalid();
            RoomPoint pt{p[0], p[1]};
            if (!(std::abs(pt.x) <= 1e12 && std::abs(pt.y) <= 1e12)) throw invalid();
            a.points.push_back(pt);
        }
        if (!room.overlapsAnnotation(a)) throw invalid();
        return a;
    }

    inline nlohmann::json roomJson(const Room &room, bool includeMaster = true)
    {
        nlohmann::json row{{"name", room.name}, {"left", room.left}, {"right", room.right}, {"top", room.top}, {"bottom", room.bottom}};
        for (const auto &a : room.annotations)
            if (includeMaster || a.layer != RoomLayer::Master) row["annotations"].push_back(annotationJson(a));
        for (const auto &image : room.images) {
            if (!includeMaster && image.layer == RoomLayer::Master) continue;
            row["images"].push_back({{"id", image.imageId}, {"placementId", image.placementId}, {"x", image.x}, {"y", image.y},
                {"width", image.width}, {"height", image.height}, {"angle", image.angle}, {"flipped", image.flipped}, {"layer", static_cast<int>(image.layer)}});
            if (image.token) {
                const auto &t = *image.token;
                auto &out = row["images"].back()["token"];
                out = {{"name", t.name}, {"showName", t.showName}, {"showHealth", t.showHealth}, {"linked", t.linked}};
                if (const auto &h = t.health)
                    out["health"] = {{"max", h->maximum}, {"current", h->current}, {"temporary", h->temporary}, {"nonLethal", h->nonLethal}};
            }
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
        if (row.contains("annotations"))
            for (const auto &j : row.at("annotations").get_ref<const nlohmann::json::array_t &>()) {
                auto a = readAnnotation(j, room);
                if (a.id.empty() || !placementIds.insert(a.id).second) throw invalid();
                room.annotations.push_back(std::move(a));
            }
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
                if (image.contains("token")) {
                    const auto &t = image.at("token");
                    auto &v = room.images.back().token.emplace();
                    t.at("name").get_to(v.name);
                    t.at("showName").get_to(v.showName);
                    t.at("showHealth").get_to(v.showHealth);
                    t.at("linked").get_to(v.linked);
                    if (t.contains("health")) {
                        const auto &h = t.at("health");
                        v.health = TokenHealth{h.at("max"), h.at("current"), h.at("temporary"), h.at("nonLethal")};
                    }
                }
            }
        return room;
    }
}
