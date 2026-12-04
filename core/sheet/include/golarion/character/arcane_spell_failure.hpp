#pragma once

#include "golarion/character/character_class_type.hpp"
#include "golarion/character/proficiencies.hpp"

#include <optional>
#include <string>

namespace golarion
{
    enum class ArcaneFailureOperation { Contribution, Adjustment, Exemption };

    struct ArcaneFailureRule
    {
        std::string id;
        std::string source;
        ArcaneFailureOperation operation;
        int points;
        std::optional<ArmorProficiency> armorCategory;
        std::optional<CharacterClassType> castingClass;
        std::optional<std::string> contributionId;

        void validate() const;
        bool operator==(const ArcaneFailureRule &) const = default;
    };

    inline constexpr std::string_view ArcaneFailureRulesResource = "spellcastings.arcaneFailureRules";
}
