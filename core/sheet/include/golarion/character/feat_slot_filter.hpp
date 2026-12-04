#pragma once

#include "golarion/character/feat_type.hpp"

#include <map>
#include <string>
#include <variant>
#include <vector>

namespace golarion
{
    struct AnyFeat {};
    struct FeatTypeFilter { FeatType type; };
    using FeatOptionRestrictions = std::map<std::string, std::map<std::string, std::vector<std::string>>>;
    struct FeatIdFilter
    {
        std::vector<std::string> ids;
        FeatOptionRestrictions allowedOptions{};
        void validate() const;
    };
    using FeatSlotFilter = std::variant<AnyFeat, FeatTypeFilter, FeatIdFilter>;
}
