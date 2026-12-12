#pragma once
#include "golarion/character/character_image.hpp"
#include <nlohmann/json_fwd.hpp>
#include <optional>

namespace golarion::persistence
{
    nlohmann::json imageToJson(const std::optional<CharacterImage> &image);
    std::optional<CharacterImage> imageFromJson(const nlohmann::json &value);
}
