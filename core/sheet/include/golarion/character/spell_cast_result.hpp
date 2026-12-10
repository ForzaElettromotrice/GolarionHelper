#pragma once

#include "golarion/character/metamagic.hpp"
#include <stdexcept>

namespace golarion
{
    // A valid cast could not produce its effects; this is not a rejected cast.
    struct SpellCastExportError final : std::invalid_argument
    {
        using std::invalid_argument::invalid_argument;
    };

    struct SpellCastResult
    {
        // -1 means unlimited; otherwise this is a positive upper bound.
        int maxTargets = -1;
        std::vector<EffectDefinition> effects;
        std::optional<MetamagicEvaluation> metamagic;
        std::optional<int> casterLevel;
    };

    // Call only after spending the slot/uses. Export failures do not refund them.
    SpellCastResult exportSpellCast(const SpellDefinition &spell, ResourceManager &caster, std::optional<MetamagicEvaluation> metamagic = std::nullopt, std::optional<int> grantedCasterLevel = std::nullopt);
}
