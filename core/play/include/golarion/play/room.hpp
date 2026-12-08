#pragma once

#include <string>

namespace golarion::play
{
    enum class RoomSide { Top, Right, Bottom, Left };

    struct Room
    {
        std::string name;
        static constexpr double cellSizeMeters = 1.5;
        int left = 0, right = 15, top = 0, bottom = 8; // Inclusive grid coordinates.

        void expand(RoomSide side, int count);
    };
}
