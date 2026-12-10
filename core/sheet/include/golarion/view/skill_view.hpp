#pragma once

#include "golarion/character/ability.hpp"
#include "golarion/character/skill.hpp"
#include "golarion/view/modifier_set_view.hpp"

#include <optional>
#include <string>
#include <vector>

namespace golarion
{
    struct SkillAbilityOptionView
    {
        std::optional<std::string> replacementId;
        std::string source;
        AbilityType abilityType;
        int abilityModifier;
        int totalValue;
        ModifierSetView modifiers;
    };

    struct SkillClassSkillGrantView
    {
        std::string id;
        std::string source;
        std::string targetResourceName;
    };

    struct SkillRankGrantView
    {
        std::string id;
        std::string source;
        std::string expression;
        int ranks;
    };

    struct SkillView
    {
        SkillType type;
        std::optional<std::string> specializationId;
        std::string name;
        std::string resourceName;
        int ranks;
        bool classSkill;
        int classSkillBonus;
        bool trainedOnly;
        bool usable;
        bool custom;
        int appliedArmorCheckPenalty;
        std::vector<SkillClassSkillGrantView> classSkillGrants;
        std::vector<SkillAbilityOptionView> abilityOptions;
        ModifierSetView modifiers;
        int effectiveRanks = 0;
        std::vector<SkillRankGrantView> rankGrants{};
        bool customClassSkill = false;
        std::vector<std::string> untrainedConditions{};
    };
}
