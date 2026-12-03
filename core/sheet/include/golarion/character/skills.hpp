#pragma once
#include "golarion/character/pending_choice.hpp"
#include "golarion/character/skill_specialization_definition.hpp"

#include "golarion/character/skill.hpp"
#include "golarion/data/skills_save_data.hpp"
#include "golarion/view/skills_view.hpp"

#include <map>
#include <set>
#include <string>

namespace golarion
{
    inline constexpr std::string_view MaxSkillRanksResource = "skill.ranks.max";

    class CharacterSheet;
    class ResourceManager;

    class Skills final
    {
    public:
        explicit Skills(ResourceManager &resourceManager);

        Skills(const Skills &) = delete;
        Skills &operator=(const Skills &) = delete;
        Skills(Skills &&) = delete;
        Skills &operator=(Skills &&) = delete;

        void setRanks(SkillType type, int ranks);
        void addCustomClassSkill(SkillType type, std::optional<std::string> specializationId = std::nullopt);
        void removeCustomClassSkill(SkillType type, std::optional<std::string> specializationId = std::nullopt);

        void addSpecialization(SkillType type, const SkillSpecializationDefinition &definition);
        void setSpecializationRanks(SkillType type, const std::string &specializationId, int ranks);
        SkillsView toView();
        SkillsSaveData toSaveData() const;

        std::vector<PendingChoice> pendingChoices();

    private:
        friend class CharacterSheet;

        void setInvestedRanks(Skill &target, int ranks);
        long long spentRanks() const;
        int maxRanks();
        Skill &skill(SkillType type);
        Skill &specialization(SkillType type, const std::string &specializationId);
        std::string removableSpecializationResourceName(SkillType type, const std::string &specializationId) const;
        void removeSpecialization(SkillType type, const std::string &specializationId);
        void load(const SkillsSaveData &data);
        void addAbilityReplacement(SkillAbilityReplacement replacement);
        void removeAbilityReplacement(std::string_view replacementId);
        void addClassSkillGrant(SkillClassSkillGrant grant);
        void removeClassSkillGrant(std::string_view grantId);
        bool hasClassSkillGrant(std::string_view resource) const;
        int armorCheckPenalty();
        void addArmorCheckPenalty(ArmorCheckPenalty penalty);
        void removeArmorCheckPenalty(std::string_view penaltyId);

        ResourceManager &resourceManager_;
        std::map<SkillType, Skill> skills_;
        std::map<SkillType, std::map<std::string, Skill>> specializations_;
        std::map<std::string, SkillAbilityReplacement> abilityReplacements_;
        std::map<std::string, SkillClassSkillGrant> classSkillGrants_;
        std::set<SkillType> customClassSkillCategories_;
        std::map<std::string, ArmorCheckPenalty> armorCheckPenalties_;
    };
}
