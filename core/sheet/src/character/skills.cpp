#include "golarion/character/skills.hpp"

#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
    struct CanonicalSpecialization
    {
        std::string_view id;
        std::string_view displayName;
    };

    constexpr std::array SpecializedSkillTypes{
        golarion::SkillType::Craft,
        golarion::SkillType::Perform,
        golarion::SkillType::Profession
    };

    constexpr std::string_view SkillRootResource = "skill.all";

    constexpr std::array<std::string_view, 3> nonproficiencyResources{
        "attack.all", "abilityCheck.str", "abilityCheck.dex"
    };

    constexpr std::array SkillCategoryResources{
        std::string_view("skill.craft"),
        std::string_view("skill.perform"),
        std::string_view("skill.profession"),
        std::string_view("skill.knowledge"),
        std::string_view("skill.armorCheckPenalty")
    };

    constexpr std::array CraftSpecializations{
        CanonicalSpecialization{.id = "alchemy", .displayName = "Alchimia"},
        CanonicalSpecialization{.id = "armor", .displayName = "Armature"},
        CanonicalSpecialization{.id = "baskets", .displayName = "Ceste"},
        CanonicalSpecialization{.id = "books", .displayName = "Libri"},
        CanonicalSpecialization{.id = "bows", .displayName = "Archi"},
        CanonicalSpecialization{.id = "calligraphy", .displayName = "Calligrafia"},
        CanonicalSpecialization{.id = "carpentry", .displayName = "Carpenteria"},
        CanonicalSpecialization{.id = "cloth", .displayName = "Tessitura"},
        CanonicalSpecialization{.id = "clothing", .displayName = "Sartoria"},
        CanonicalSpecialization{.id = "glass", .displayName = "Vetreria"},
        CanonicalSpecialization{.id = "jewelry", .displayName = "Oreficeria"},
        CanonicalSpecialization{.id = "leather", .displayName = "Lavorare Pellami"},
        CanonicalSpecialization{.id = "locks", .displayName = "Ferramenta"},
        CanonicalSpecialization{.id = "paintings", .displayName = "Pittura"},
        CanonicalSpecialization{.id = "pottery", .displayName = "Ceramica"},
        CanonicalSpecialization{.id = "sculptures", .displayName = "Scultura"},
        CanonicalSpecialization{.id = "ships", .displayName = "Costruire Navi"},
        CanonicalSpecialization{.id = "shoes", .displayName = "Riparare Scarpe"},
        CanonicalSpecialization{.id = "stonemasonry", .displayName = "Lavori in Muratura"},
        CanonicalSpecialization{.id = "traps", .displayName = "Costruire Trappole"},
        CanonicalSpecialization{.id = "weapons", .displayName = "Armi"}
    };

    constexpr std::array PerformSpecializations{
        CanonicalSpecialization{.id = "singing", .displayName = "Canto"},
        CanonicalSpecialization{.id = "comedy", .displayName = "Commedia"},
        CanonicalSpecialization{.id = "dance", .displayName = "Danza"},
        CanonicalSpecialization{.id = "oratory", .displayName = "Oratoria"},
        CanonicalSpecialization{.id = "acting", .displayName = "Recitazione"},
        CanonicalSpecialization{.id = "stringInstruments", .displayName = "Strumenti a Corda"},
        CanonicalSpecialization{.id = "windInstruments", .displayName = "Strumenti a Fiato"},
        CanonicalSpecialization{.id = "percussionInstruments", .displayName = "Strumenti a Percussione"},
        CanonicalSpecialization{.id = "keyboardInstruments", .displayName = "Strumenti a Tastiera"}
    };

    constexpr std::array ProfessionSpecializations{
        CanonicalSpecialization{.id = "animalBreeder", .displayName = "Allevatore"},
        CanonicalSpecialization{.id = "architect", .displayName = "Architetto"},
        CanonicalSpecialization{.id = "lawyer", .displayName = "Avvocato"},
        CanonicalSpecialization{.id = "boatman", .displayName = "Barcaiolo"},
        CanonicalSpecialization{.id = "librarian", .displayName = "Bibliotecario"},
        CanonicalSpecialization{.id = "brewer", .displayName = "Birraio"},
        CanonicalSpecialization{.id = "forester", .displayName = "Boscaiolo"},
        CanonicalSpecialization{.id = "hunter", .displayName = "Cacciatore"},
        CanonicalSpecialization{.id = "caravaner", .displayName = "Carovaniere"},
        CanonicalSpecialization{.id = "tanner", .displayName = "Conciatore"},
        CanonicalSpecialization{.id = "constable", .displayName = "Conestabile"},
        CanonicalSpecialization{.id = "accountant", .displayName = "Contabile"},
        CanonicalSpecialization{.id = "farmer", .displayName = "Contadino"},
        CanonicalSpecialization{.id = "courtier", .displayName = "Cortigiano"},
        CanonicalSpecialization{.id = "cook", .displayName = "Cuoco"},
        CanonicalSpecialization{.id = "herbalist", .displayName = "Erborista"},
        CanonicalSpecialization{.id = "pharmacist", .displayName = "Farmacista"},
        CanonicalSpecialization{.id = "baker", .displayName = "Fornaio"},
        CanonicalSpecialization{.id = "gardener", .displayName = "Giardiniere"},
        CanonicalSpecialization{.id = "gambler", .displayName = "Giocatore d'Azzardo"},
        CanonicalSpecialization{.id = "guide", .displayName = "Guida"},
        CanonicalSpecialization{.id = "engineer", .displayName = "Ingegnere"},
        CanonicalSpecialization{.id = "midwife", .displayName = "Levatrice"},
        CanonicalSpecialization{.id = "innkeeper", .displayName = "Locandiere"},
        CanonicalSpecialization{.id = "butcher", .displayName = "Macellaio"},
        CanonicalSpecialization{.id = "sailor", .displayName = "Marinaio"},
        CanonicalSpecialization{.id = "merchant", .displayName = "Mercante"},
        CanonicalSpecialization{.id = "miner", .displayName = "Minatore"},
        CanonicalSpecialization{.id = "miller", .displayName = "Mugnaio"},
        CanonicalSpecialization{.id = "shepherd", .displayName = "Pastore"},
        CanonicalSpecialization{.id = "fisherman", .displayName = "Pescatore"},
        CanonicalSpecialization{.id = "scribe", .displayName = "Scrivano"},
        CanonicalSpecialization{.id = "steward", .displayName = "Siniscalco"},
        CanonicalSpecialization{.id = "soldier", .displayName = "Soldato"},
        CanonicalSpecialization{.id = "stableMaster", .displayName = "Stalliere"},
        CanonicalSpecialization{.id = "woodcutter", .displayName = "Taglialegna"}
    };

    bool isKnowledge(golarion::SkillType type)
    {
        return type >= golarion::SkillType::KnowledgeArcana && type <= golarion::SkillType::KnowledgeReligion;
    }

    std::string parentResourceFor(golarion::SkillType type)
    {
        if (golarion::requiresSpecialization(type))
        {
            return std::string(golarion::resourceName(type));
        }
        if (isKnowledge(type))
        {
            return "skill.knowledge";
        }
        if (golarion::appliesArmorCheckPenalty(type))
        {
            return "skill.armorCheckPenalty";
        }
        return std::string(SkillRootResource);
    }

    bool isCanonicalSpecialization(golarion::SkillType type, std::string_view specializationId)
    {
        const auto containsId = [specializationId](const auto &specializations)
        {
            return std::ranges::any_of(specializations, [specializationId](const CanonicalSpecialization &specialization)
            {
                return specialization.id == specializationId;
            });
        };

        switch (type)
        {
            case golarion::SkillType::Craft:
                return containsId(CraftSpecializations);
            case golarion::SkillType::Perform:
                return containsId(PerformSpecializations);
            case golarion::SkillType::Profession:
                return containsId(ProfessionSpecializations);
            default:
                return false;
        }
    }
}

namespace golarion
{
    std::vector<PendingChoice> Skills::pendingChoices()
    {
        const int maximum = maxRanks();
        const auto spent = spentRanks();
        if (spent > std::numeric_limits<int>::max()) throw std::overflow_error("spent skill ranks exceed integer range");
        const auto remaining = maximum - static_cast<int>(spent);
        if (remaining > 0)
            return {{SkillRanksChoiceReference{}, "Assegna i gradi abilità", static_cast<std::size_t>(remaining), false}};
        return {};
    }

    Skills::Skills(ResourceManager &resourceManager) : resourceManager_(resourceManager)
    {
        resourceManager_.registerAccumulatedResource(MaxSkillRanksResource);
        for (AbilityType abilityType : {AbilityType::Strength, AbilityType::Dexterity, AbilityType::Constitution, AbilityType::Intelligence, AbilityType::Wisdom, AbilityType::Charisma})
        {
            resourceManager_.registerEnhanceableResource(skillCheckResourceName(abilityType));
        }
        resourceManager_.registerEnhanceableResource(SkillRootResource);
        resourceManager_.registerEnhanceableResource("untrained.skill.all");
        for (std::string_view category : SkillCategoryResources)
        {
            resourceManager_.registerEnhanceableResource(category, {std::string(SkillRootResource)});
            resourceManager_.registerEnhanceableResource("untrained." + std::string(category), {"untrained.skill.all"});
        }
        resourceManager_.registerCollectionResource<ArmorCheckPenalty>(ArmorCheckPenaltiesResource, [this](ArmorCheckPenalty penalty)
        {
            addArmorCheckPenalty(std::move(penalty));
        }, [this](std::string_view penaltyId)
        {
            removeArmorCheckPenalty(penaltyId);
        });

        for (SkillType type : SpecializedSkillTypes)
        {
            specializations_.try_emplace(type);
        }

        const std::size_t skillTypeCount = static_cast<std::size_t>(SkillType::Fly) + 1;
        for (std::size_t index = 0; index < skillTypeCount; ++index)
        {
            const SkillType type = static_cast<SkillType>(index);
            if (requiresSpecialization(type))
            {
                continue;
            }

            auto [entry, inserted] = skills_.emplace(std::piecewise_construct, std::forward_as_tuple(type), std::forward_as_tuple(type));
            if (!inserted)
            {
                throw std::logic_error("standard skill is duplicated");
            }
            entry->second.registerResources(resourceManager_, {parentResourceFor(type)});
        }

        for (const CanonicalSpecialization &specialization : CraftSpecializations)
        {
            addSpecialization(SkillType::Craft, {std::string(specialization.id), std::string(specialization.displayName)});
        }
        for (const CanonicalSpecialization &specialization : PerformSpecializations)
        {
            addSpecialization(SkillType::Perform, {std::string(specialization.id), std::string(specialization.displayName)});
        }
        for (const CanonicalSpecialization &specialization : ProfessionSpecializations)
        {
            addSpecialization(SkillType::Profession, {std::string(specialization.id), std::string(specialization.displayName)});
        }
        resourceManager_.registerCollectionResource<SkillAbilityReplacement>(SkillAbilityReplacementsResource, [this](SkillAbilityReplacement replacement)
        {
            addAbilityReplacement(std::move(replacement));
        }, [this](std::string_view replacementId)
        {
            removeAbilityReplacement(replacementId);
        });
        resourceManager_.registerCollectionResource<SkillClassSkillGrant>(SkillClassSkillGrantsResource, [this](SkillClassSkillGrant grant)
        {
            addClassSkillGrant(std::move(grant));
        }, [this](std::string_view grantId)
        {
            removeClassSkillGrant(grantId);
        });
    }

    long long Skills::spentRanks() const
    {
        long long spent = 0;
        for (const auto &[type, entry] : skills_) spent += entry.ranks_;
        for (const auto &[type, entries] : specializations_)
            for (const auto &[id, entry] : entries) spent += entry.ranks_;
        return spent;
    }

    int Skills::maxRanks()
    {
        return std::max(0, resourceManager_.contributionTotal(MaxSkillRanksResource));
    }

    void Skills::setInvestedRanks(Skill &target, int ranks)
    {
        if (ranks > target.ranks_)
        {
            if (ranks > resourceManager_.targetValue("level"))
                throw std::invalid_argument("invested skill ranks cannot exceed character level");
            if (spentRanks() - target.ranks_ + ranks > maxRanks())
                throw std::invalid_argument("total invested skill ranks cannot exceed the skill rank budget");
        }
        target.setRanks(ranks);
    }

    void Skills::setRanks(SkillType type, int ranks)
    {
        setInvestedRanks(skill(type), ranks);
    }

    void Skills::addSpecialization(SkillType type, const SkillSpecializationDefinition &definition)
    {
        const auto &[specializationId, specialization] = definition;
        if (!requiresSpecialization(type))
        {
            throw std::invalid_argument("skill does not support specializations");
        }

        const std::string normalizedId = normalize(specializationId);
        auto &specializedSkills = specializations_.at(type);
        if (specializedSkills.contains(normalizedId))
        {
            throw std::invalid_argument("skill specialization is already registered: " + normalizedId);
        }

        auto [entry, inserted] = specializedSkills.emplace(std::piecewise_construct, std::forward_as_tuple(normalizedId), std::forward_as_tuple(type, normalizedId, specialization));
        if (!inserted)
        {
            throw std::logic_error("skill specialization insertion failed");
        }

        entry->second.registerResources(resourceManager_, {parentResourceFor(type)});
    }

    void Skills::setSpecializationRanks(SkillType type, const std::string &specializationId, int ranks)
    {
        setInvestedRanks(specialization(type, specializationId), ranks);
    }

    void Skills::addCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        if (!specializationId && requiresSpecialization(type))
        {
            if (hasClassSkillGrant(resourceName(type)) || !customClassSkillCategories_.insert(type).second)
                throw std::invalid_argument("skill category is already a class skill");
            return;
        }
        Skill &target = specializationId ? specialization(type, *specializationId) : skill(type);
        if (target.customClassSkill_ || hasClassSkillGrant(target.resourceName_) || customClassSkillCategories_.contains(type))
            throw std::invalid_argument("skill is already a class skill");
        target.customClassSkill_ = true;
    }

    void Skills::removeCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        if (!specializationId && requiresSpecialization(type))
        {
            if (customClassSkillCategories_.erase(type) == 0)
                throw std::invalid_argument("skill category has no custom class-skill grant");
            return;
        }
        Skill &target = specializationId ? specialization(type, *specializationId) : skill(type);
        if (!target.customClassSkill_) throw std::invalid_argument("skill has no custom class-skill grant");
        target.customClassSkill_ = false;
    }

    SkillsView Skills::toView()
    {
        int otherPenalty = 0;
        long long equipmentPenalty = 0;
        int nonproficiencyPenalty = 0;
        std::vector<ArmorCheckPenaltySourceView> armorCheckPenaltySourceViews;
        armorCheckPenaltySourceViews.reserve(armorCheckPenalties_.size());
        for (const auto &[id, penalty] : armorCheckPenalties_)
        {
            const int resolvedValue = resourceManager_.evaluateExpression(penalty.expression_);
            if (resolvedValue < 0) throw std::invalid_argument("armor check penalty must not be negative");
            if (penalty.armorCategory_)
            {
                equipmentPenalty += resolvedValue;
                if (equipmentPenalty > std::numeric_limits<int>::max()) throw std::overflow_error("combined armor check penalty exceeds integer range");
                if (!resourceManager_.targetValue(armorProficiencyTarget(*penalty.armorCategory_))) nonproficiencyPenalty += resolvedValue;
            }
            else otherPenalty = std::max(otherPenalty, resolvedValue);
            armorCheckPenaltySourceViews.push_back(ArmorCheckPenaltySourceView{
                .id = id,
                .source = penalty.source_,
                .expression = penalty.expression_,
                .resolvedValue = resolvedValue,
                .constraining = false
            });
        }

        const int resolvedArmorCheckPenalty = std::max(otherPenalty, static_cast<int>(equipmentPenalty));
        for (auto &source : armorCheckPenaltySourceViews)
            source.constraining = armorCheckPenalties_.at(source.id).armorCategory_
                ? equipmentPenalty == resolvedArmorCheckPenalty : source.resolvedValue == resolvedArmorCheckPenalty;

        std::size_t skillCount = skills_.size();
        for (const auto &entry : specializations_)
        {
            skillCount += entry.second.size();
        }

        std::vector<SkillView> skillViews;
        skillViews.reserve(skillCount);

        for (const auto &entry : skills_)
        {
            skillViews.push_back(entry.second.toView(resourceManager_, abilityReplacements_, classSkillGrants_, resolvedArmorCheckPenalty, false, nonproficiencyPenalty));
        }

        for (const auto &[type, specializedSkills] : specializations_)
        {
            for (const auto &[specializationId, specializedSkill] : specializedSkills)
            {
                SkillView view = specializedSkill.toView(resourceManager_, abilityReplacements_, classSkillGrants_, resolvedArmorCheckPenalty,
                    customClassSkillCategories_.contains(type), nonproficiencyPenalty);
                view.custom = !isCanonicalSpecialization(type, specializationId);
                skillViews.push_back(std::move(view));
            }
        }

        std::ranges::sort(skillViews, [](const SkillView &left, const SkillView &right)
        {
            if (left.type != right.type)
            {
                return left.type < right.type;
            }
            return left.specializationId < right.specializationId;
        });

        const int maxRanks = this->maxRanks();
        const auto spentRanks = this->spentRanks();
        if (spentRanks > std::numeric_limits<int>::max()) throw std::overflow_error("spent skill ranks exceed integer range");
        std::vector<SkillsView::CategoryClassSkillView> categories;
        for (const SkillType type : SpecializedSkillTypes)
        {
            const bool custom = customClassSkillCategories_.contains(type);
            categories.push_back({type, custom || hasClassSkillGrant(resourceName(type)), custom});
        }
        return SkillsView{
            .armorCheckPenalty = ArmorCheckPenaltyView{
                .total = resolvedArmorCheckPenalty,
                .sources = std::move(armorCheckPenaltySourceViews),
                .nonproficiencyPenalty = nonproficiencyPenalty
            },
            .skills = std::move(skillViews),
            .maxRanks = maxRanks,
            .spentRanks = static_cast<int>(spentRanks),
            .remainingRanks = maxRanks - static_cast<int>(spentRanks),
            .categoryClassSkills = std::move(categories)
        };
    }

    SkillsSaveData Skills::toSaveData() const
    {
        std::size_t skillCount = skills_.size();
        for (const auto &entry : specializations_)
        {
            skillCount += entry.second.size();
        }

        std::vector<SkillSaveData> skillData;
        skillData.reserve(skillCount);

        for (const auto &entry : skills_)
        {
            skillData.push_back(entry.second.toSaveData());
        }

        for (const auto &[type, specializedSkills] : specializations_)
        {
            for (const auto &[specializationId, specializedSkill] : specializedSkills)
            {
                SkillSaveData data = specializedSkill.toSaveData();
                data.custom = !isCanonicalSpecialization(type, specializationId);
                skillData.push_back(std::move(data));
            }
        }

        std::ranges::sort(skillData, [](const SkillSaveData &left, const SkillSaveData &right)
        {
            if (left.type != right.type)
            {
                return left.type < right.type;
            }
            return left.specializationId < right.specializationId;
        });

        return SkillsSaveData{.skills = std::move(skillData),
            .customClassSkillCategories = {customClassSkillCategories_.begin(), customClassSkillCategories_.end()}};
    }

    void Skills::load(const SkillsSaveData &data)
    {
        std::set<SkillType> categories;
        for (const auto type : data.customClassSkillCategories)
            if (!requiresSpecialization(type) || !categories.insert(type).second)
                throw std::invalid_argument("invalid custom class-skill category in save data");
        using SkillIdentity = std::pair<SkillType, std::string>;
        std::set<SkillIdentity> identities;
        for (const SkillSaveData &skillData : data.skills)
        {
            if (skillData.ranks < 0)
            {
                throw std::invalid_argument("skill ranks must not be negative");
            }

            const bool specialized = requiresSpecialization(skillData.type);
            if (!specialized)
            {
                if (skillData.specializationId || skillData.specialization || skillData.custom)
                {
                    throw std::invalid_argument("standard skill save contains specialization data");
                }
                if (!identities.emplace(skillData.type, std::string{}).second)
                {
                    throw std::invalid_argument("skill is duplicated in save data");
                }
                continue;
            }

            if (!skillData.specializationId || !skillData.specialization)
            {
                throw std::invalid_argument("specialized skill save is missing specialization data");
            }

            const std::string normalizedId = normalize(*skillData.specializationId);
            const bool canonical = isCanonicalSpecialization(skillData.type, normalizedId);
            if (skillData.custom == canonical)
            {
                throw std::invalid_argument("skill specialization kind does not match the canonical catalog: " + normalizedId);
            }
            if (!identities.emplace(skillData.type, normalizedId).second)
            {
                throw std::invalid_argument("skill specialization is duplicated in save data: " + normalizedId);
            }

        }

        for (const auto &entry : skills_)
        {
            if (!identities.contains(SkillIdentity{entry.first, std::string{}}))
            {
                throw std::invalid_argument("standard skill is missing from save data");
            }
        }
        for (const auto &[type, specializedSkills] : specializations_)
        {
            for (const auto &entry : specializedSkills)
            {
                if (!identities.contains(SkillIdentity{type, entry.first}))
                {
                    throw std::invalid_argument("canonical skill specialization is missing from save data: " + entry.first);
                }
            }
        }

        for (const SkillSaveData &skillData : data.skills)
        {
            if (skillData.custom)
            {
                addSpecialization(skillData.type, {*skillData.specializationId, *skillData.specialization});
            }
        }

        for (const SkillSaveData &skillData : data.skills)
        {
            if (requiresSpecialization(skillData.type))
            {
                specialization(skillData.type, *skillData.specializationId).setRanks(skillData.ranks);
                specialization(skillData.type, *skillData.specializationId).customClassSkill_ = skillData.customClassSkill;
                continue;
            }

            Skill &standardSkill = skill(skillData.type);
            standardSkill.setRanks(skillData.ranks);
            standardSkill.customClassSkill_ = skillData.customClassSkill;
        }
        customClassSkillCategories_ = std::move(categories);
    }

    std::string Skills::removableSpecializationResourceName(SkillType type, const std::string &specializationId) const
    {
        if (!requiresSpecialization(type))
        {
            throw std::invalid_argument("skill does not support specializations");
        }

        const std::string normalizedId = normalize(specializationId);
        const auto &specializedSkills = specializations_.at(type);
        if (!specializedSkills.contains(normalizedId))
        {
            throw std::invalid_argument("skill specialization is not registered: " + normalizedId);
        }
        if (isCanonicalSpecialization(type, normalizedId))
        {
            throw std::invalid_argument("canonical skill specialization cannot be removed: " + normalizedId);
        }

        return std::string(resourceName(type)) + "." + normalizedId;
    }

    void Skills::removeSpecialization(SkillType type, const std::string &specializationId)
    {
        const std::string normalizedId = normalize(specializationId);
        const std::string specializationResource = removableSpecializationResourceName(type, normalizedId);
        if (!specializations_.at(type).at(normalizedId).rankGrants_.empty())
            throw std::invalid_argument("skill specialization has active rank grants");
        for (const auto &[replacementId, replacement] : abilityReplacements_)
        {
            if (replacement.targetResourceName_ == specializationResource)
            {
                throw std::invalid_argument("skill specialization is targeted by ability replacement: " + replacementId);
            }
        }
        for (const auto &[grantId, grant] : classSkillGrants_)
        {
            if (grant.targetResourceName_ == specializationResource)
            {
                throw std::invalid_argument("skill specialization is targeted by class skill grant: " + grantId);
            }
        }
        resourceManager_.requireRemovableEnhanceableResource(specializationResource);
        resourceManager_.unregisterEnhanceableResource("untrained." + specializationResource);
        resourceManager_.unregisterEnhanceableResource(specializationResource);
        resourceManager_.unregisterCollectionResource(skillRankGrantsResource(type, normalizedId));
        specializations_.at(type).erase(normalizedId);
    }

    Skill &Skills::skill(SkillType type)
    {
        auto entry = skills_.find(type);
        if (entry == skills_.end())
        {
            if (requiresSpecialization(type))
            {
                throw std::invalid_argument("skill requires a specialization");
            }
            throw std::invalid_argument("skill is not registered");
        }
        return entry->second;
    }

    Skill &Skills::specialization(SkillType type, const std::string &specializationId)
    {
        if (!requiresSpecialization(type))
        {
            throw std::invalid_argument("skill does not support specializations");
        }

        const std::string normalizedId = normalize(specializationId);
        auto &specializedSkills = specializations_.at(type);
        auto entry = specializedSkills.find(normalizedId);
        if (entry == specializedSkills.end())
        {
            throw std::invalid_argument("skill specialization is not registered: " + normalizedId);
        }
        return entry->second;
    }

    void Skills::addAbilityReplacement(SkillAbilityReplacement replacement)
    {
        if (!resourceManager_.enhanceableResourceIsOrInheritsFrom(replacement.targetResourceName_, SkillRootResource))
        {
            throw std::invalid_argument("skill ability replacement target is not a skill resource: " + replacement.targetResourceName_);
        }

        const std::string id = replacement.id_;
        if (!abilityReplacements_.emplace(id, std::move(replacement)).second)
        {
            throw std::invalid_argument("skill ability replacement is already registered: " + id);
        }
    }

    void Skills::removeAbilityReplacement(std::string_view replacementId)
    {
        const std::string id = normalize(replacementId);
        if (abilityReplacements_.erase(id) == 0)
        {
            throw std::invalid_argument("skill ability replacement is not registered: " + id);
        }
    }

    bool Skills::hasClassSkillGrant(std::string_view resource) const
    {
        return std::ranges::any_of(classSkillGrants_, [&](const auto &entry)
        {
            return resourceManager_.enhanceableResourceIsOrInheritsFrom(resource, entry.second.targetResourceName_);
        });
    }

    void Skills::addClassSkillGrant(SkillClassSkillGrant grant)
    {
        if (!resourceManager_.enhanceableResourceIsOrInheritsFrom(grant.targetResourceName_, SkillRootResource))
        {
            throw std::invalid_argument("class skill grant target is not a skill resource: " + grant.targetResourceName_);
        }

        const std::string id = grant.id_;
        if (!classSkillGrants_.emplace(id, std::move(grant)).second)
        {
            throw std::invalid_argument("class skill grant is already registered: " + id);
        }
    }

    void Skills::removeClassSkillGrant(std::string_view grantId)
    {
        const std::string id = normalize(grantId);
        if (classSkillGrants_.erase(id) == 0)
        {
            throw std::invalid_argument("class skill grant is not registered: " + id);
        }
    }

    void Skills::addArmorCheckPenalty(ArmorCheckPenalty penalty)
    {
        const std::string id = penalty.id_;
        auto [it, inserted] = armorCheckPenalties_.emplace(id, std::move(penalty));
        if (!inserted)
        {
            throw std::invalid_argument("armor check penalty is already registered: " + id);
        }
        auto &entry = it->second;
        if (!entry.armorCategory_) return;
        std::size_t registered = 0;
        try
        {
            Modifier modifier({.type = ModifierType::Penalty, .source = entry.source_, .description = "Mancata competenza",
                .bonusType = std::nullopt, .expression = entry.expression_, .requirements = {Requirement("@" + armorProficiencyTarget(*entry.armorCategory_) + " == 0", "Competenza acquisita")}});
            entry.nonproficiencyModifierId_ = modifier.id();
            for (const auto resource : nonproficiencyResources)
            {
                resourceManager_.addModifier(resource, modifier);
                ++registered;
            }
        }
        catch (...)
        {
            while (registered) resourceManager_.removeModifier(nonproficiencyResources[--registered], entry.nonproficiencyModifierId_);
            armorCheckPenalties_.erase(it);
            throw;
        }
    }

    void Skills::removeArmorCheckPenalty(std::string_view penaltyId)
    {
        const std::string id = normalize(penaltyId);
        const auto it = armorCheckPenalties_.find(id);
        if (it == armorCheckPenalties_.end())
        {
            throw std::invalid_argument("armor check penalty is not registered: " + id);
        }
        if (it->second.armorCategory_)
            for (const auto resource : nonproficiencyResources) resourceManager_.removeModifier(resource, it->second.nonproficiencyModifierId_);
        armorCheckPenalties_.erase(it);
    }
}
