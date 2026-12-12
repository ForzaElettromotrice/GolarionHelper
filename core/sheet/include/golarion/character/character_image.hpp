#pragma once

#include <cstdint>
#include <vector>

namespace golarion
{
    enum class CharacterImageFormat
    {
        Png,
        Jpeg,
        WebP
    };

    struct CharacterImage
    {
        CharacterImageFormat format;
        std::vector<std::uint8_t> bytes;

        bool operator==(const CharacterImage &) const = default;
    };
}
