#pragma once

#include "golarion/character/ability.hpp"
#include "golarion/character/spell_slot_id.hpp"

#include <map>
#include <optional>
#include <set>
#include <string>

namespace golarion
{
    struct SpellSlotGrant
    {
        std::string id;
        std::string source;
        std::map<int, int> dailyCapacityByLevel;
        // Unset uses the casting list; an explicitly empty set allows no spells.
        std::optional<std::set<std::string>> allowedSpellIds = std::nullopt;
        // For ability bonus pools the keys are unlocked levels and capacities follow the live score.
        std::optional<AbilityType> bonusSlotAbility = std::nullopt;
        bool usesCastingAbility = false;
    };

    SpellSlotGrant normalizeSpellSlotGrant(SpellSlotGrant grant);
}
