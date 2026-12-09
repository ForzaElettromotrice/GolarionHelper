#pragma once
#include <cstddef>
namespace golarion::play::detail
{
    inline constexpr std::size_t ImageChunkBytes = 128 * 1024;
    inline constexpr std::size_t ImageLimitBytes = 64 * 1024 * 1024;
}
