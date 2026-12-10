#include "golarion/character/spell_catalog.hpp"
#include "golarion/character/spell_definition_json.hpp"
#include "golarion/character/spellcasting.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace golarion
{
    SpellCastResult Spellcasting::exportCast(MetamagicEvaluation evaluation)
    {
        const auto &spell = spellDefinition(evaluation.spellId);
        return exportSpellCast(spell, resources_, std::move(evaluation));
    }

    MetamagicUsagePools Spellcasting::usagePools() const
    {
        return metamagic_.usagePools();
    }

    std::string spellPenetrationResource(std::string_view castingId)
    {
        return "spellcasting." + normalize(castingId) + ".spellPenetration";
    }

    std::string concentrationResource(std::string_view castingId)
    {
        return "spellcasting." + normalize(castingId) + ".concentration";
    }

    std::string casterLevelResource(std::string_view castingId)
    {
        return "spellcasting." + normalize(castingId) + ".casterLevel";
    }

    std::string spellSaveDcResource(std::string_view castingId)
    {
        return "spellcasting." + normalize(castingId) + ".saveDC";
    }

    std::string spellSlotsResource(std::string_view castingId)
    {
        return "spellcasting." + normalize(castingId) + ".slots";
    }

    const SpellDefinition &Spellcasting::spellDefinition(std::string_view id) const
    {
        return catalog_ ? catalog_->get(id) : SpellDefinitionManager::instance().get(id);
    }

    Spellcasting::~Spellcasting()
    {
        resources_.releaseScopedModifierResource(concentrationResource_);
        if (casterLevelExpression_)
        {
            resources_.releaseScopedModifierResource(spellPenetrationResource_);
            resources_.releaseScopedModifierResource(casterLevelResource_);
        }
        resources_.releaseScopedModifierResource(saveDcResource_);
        resources_.unregisterAccumulatedResource(cantripsResource_);
        resources_.unregisterCollectionResource(slotsResource_);
    }

    Spellcasting::Spellcasting(ResourceManager &resources, std::string_view castingId, CharacterClassType spellListClass, const SpellCatalog *catalog, bool allowManualRepertoire)
        : catalog_(catalog), resources_(resources), slotsResource_(spellSlotsResource(castingId)), cantripsResource_("spellcasting." + normalize(castingId) + ".atWillCantrips"), saveDcResource_(spellSaveDcResource(castingId)), casterLevelResource_(casterLevelResource(castingId)), concentrationResource_(concentrationResource(castingId)), spellPenetrationResource_(spellPenetrationResource(castingId)), spellListClass_(spellListClass), repertoire_(resources, castingId, spellListClass, allowManualRepertoire, [this](std::string_view id) -> const SpellDefinition & { return spellDefinition(id); }), metamagic_(resources, castingId)
    {
        switch (spellListClass_)
        {
        case CharacterClassType::Adept:
        case CharacterClassType::Alchemist:
        case CharacterClassType::Antipaladin:
        case CharacterClassType::Arcanist:
        case CharacterClassType::Sorcerer:
        case CharacterClassType::Skald:
        case CharacterClassType::Oracle:
        case CharacterClassType::Warpriest:
        case CharacterClassType::Investigator:
        case CharacterClassType::Wizard:
        case CharacterClassType::Bard:
        case CharacterClassType::Hunter:
        case CharacterClassType::Cleric:
        case CharacterClassType::Summoner:
        case CharacterClassType::UnchainedSummoner:
        case CharacterClassType::Druid:
        case CharacterClassType::Witch:
        case CharacterClassType::Inquisitor:
        case CharacterClassType::Bloodrager:
        case CharacterClassType::Magus:
        case CharacterClassType::Medium:
        case CharacterClassType::Mesmerist:
        case CharacterClassType::Occultist:
        case CharacterClassType::Paladin:
        case CharacterClassType::Psychic:
        case CharacterClassType::Ranger:
        case CharacterClassType::Shaman:
        case CharacterClassType::Spiritualist:
            break;
        default:
            throw std::invalid_argument("invalid spell list");
        }
        resources_.registerCollectionResource<SpellSlotGrant>(slotsResource_,
            [this](SpellSlotGrant grant) { grantSlots(std::move(grant)); },
            [this](std::string_view id) { revokeSlots(id); });
        try { resources_.registerAccumulatedResource(cantripsResource_); }
        catch (...) { resources_.unregisterCollectionResource(slotsResource_); throw; }
        try { resources_.registerScopedModifierResource(saveDcResource_); }
        catch (...)
        {
            resources_.unregisterAccumulatedResource(cantripsResource_);
            resources_.unregisterCollectionResource(slotsResource_);
            throw;
        }
        try { resources_.registerScopedModifierResource(concentrationResource_); }
        catch (...)
        {
            resources_.releaseScopedModifierResource(saveDcResource_);
            resources_.unregisterAccumulatedResource(cantripsResource_);
            resources_.unregisterCollectionResource(slotsResource_);
            throw;
        }
    }

    bool Spellcasting::hasAtWillCantrips() const
    {
        return resources_.contributionTotal(cantripsResource_) > 0;
    }

    namespace
    {
        int abilityBonusSlots(int modifier, int spellLevel)
        {
            return modifier < spellLevel ? 0 : 1 + (modifier - spellLevel) / 4;
        }

        int abilityModifier(ResourceManager &resources, AbilityType ability)
        {
            return resources.targetValue(std::string(resourceName(ability)) + "Mod");
        }

        void resolveBonusSlots(SpellSlotGrant &pool, ResourceManager &resources)
        {
            if (!pool.bonusSlotAbility) return;
            const auto modifier = abilityModifier(resources, *pool.bonusSlotAbility);
            for (auto &[level, count] : pool.dailyCapacityByLevel) count = abilityBonusSlots(modifier, level);
        }
    }

    std::map<std::string, SpellSlotGrant> Spellcasting::slotPools() const
    {
        auto pools = slotPools_;
        for (auto &[id, pool] : pools) resolveBonusSlots(pool, resources_);
        return pools;
    }

    SpellSlotGrant Spellcasting::castingPool(std::string_view groupId) const
    {
        auto pool = slotPools_.at(std::string(groupId));
        resolveBonusSlots(pool, resources_);
        return pool;
    }

    SpellSlotId Spellcasting::checkedCastingSlot(const SpellSlotId &slot, bool restoring) const
    {
        SpellSlotId key{normalize(slot.groupId), slot.spellLevel, slot.index};
        const auto group = slotPools_.find(key.groupId);
        if (group == slotPools_.end()) throw std::invalid_argument("spell slot group is not registered");
        const auto level = group->second.dailyCapacityByLevel.find(key.spellLevel);
        if (level == group->second.dailyCapacityByLevel.end()) throw std::invalid_argument("spell slot level does not exist");
        int capacity = level->second;
        if (const auto ability = group->second.bonusSlotAbility)
        {
            // A saved expenditure or preparation can outlast an ability bonus.
            const int modifier = restoring ? (std::numeric_limits<int>::max() - 10) / 2 : abilityModifier(resources_, *ability);
            capacity = abilityBonusSlots(modifier, key.spellLevel);
        }
        if (key.index >= static_cast<std::size_t>(capacity)) throw std::invalid_argument("spell slot does not exist");
        return key;
    }

    SpellSlotGrant normalizeSpellSlotGrant(SpellSlotGrant grant)
    {
        grant.id = normalize(grant.id);
        grant.source = normalize(grant.source);
        if (grant.dailyCapacityByLevel.empty())
            throw std::invalid_argument("spell slot grant must contain at least one level");
        for (const auto &[level, capacity] : grant.dailyCapacityByLevel)
        {
            if (level < 0 || level > 9)
                throw std::invalid_argument("spell slot level must be between 0 and 9");
            if ((grant.bonusSlotAbility || grant.usesCastingAbility) && (level == 0 || capacity != 0 || grant.allowedSpellIds))
                throw std::invalid_argument("invalid ability bonus spell slot grant");
            if (!grant.bonusSlotAbility && !grant.usesCastingAbility && capacity <= 0)
                throw std::invalid_argument("spell slot capacity must be positive");
        }
        if (grant.allowedSpellIds)
        {
            std::set<std::string> ids;
            for (const auto &id : *grant.allowedSpellIds)
                if (!ids.insert(normalize(id)).second)
                    throw std::invalid_argument("duplicate normalized spell ID in slot filter");
            grant.allowedSpellIds = std::move(ids);
        }
        return grant;
    }

    void Spellcasting::grantSlots(SpellSlotGrant grant)
    {
        if (grant.usesCastingAbility)
        {
            if (!castingAbility_) throw std::invalid_argument("bonus slots require a casting ability");
            grant.bonusSlotAbility = castingAbility_;
            grant.source += " · " + std::string(displayName(*castingAbility_));
        }
        grant = normalizeSpellSlotGrant(std::move(grant));
        const auto id = grant.id;
        if (!slotPools_.emplace(id, std::move(grant)).second)
            throw std::invalid_argument("spell slot grant is already registered: " + id);
    }

    void Spellcasting::revokeSlots(std::string_view id)
    {
        const auto normalizedId = normalize(id);
        if (!slotPools_.contains(normalizedId))
            throw std::invalid_argument("spell slot grant is not registered");
        onSlotGroupRemoved(normalizedId);
        slotPools_.erase(normalizedId);
    }

    void Spellcasting::evaluateCastParameters(MetamagicEvaluation &evaluation) const
    {
        requireCastingAbility(evaluation.effectiveSpellLevel);
        if (!castingAbility_ && !casterLevelExpression_) return;
        const auto &spell = spellDefinition(evaluation.spellId);
        const std::vector<std::string> conditions{"spell." + spell.id, "school." + std::string(spellSchoolId(spell.school))};
        if (casterLevelExpression_)
        {
            const long long base = resources_.evaluateExpression(*casterLevelExpression_);
            auto casterLevelConditions = conditions;
            for (const auto descriptor : spell.descriptors)
                casterLevelConditions.push_back("descriptor." + std::string(spellDescriptorId(descriptor)));
            const auto level = base + resources_.modifierSetView(casterLevelResource_, casterLevelConditions).total;
            if (level < std::numeric_limits<int>::min() || level > std::numeric_limits<int>::max())
                throw std::overflow_error("caster level is out of range");
            evaluation.casterLevel = static_cast<int>(level);
            if (spell.spellResistanceType != SpellResistanceType::No)
            {
                const std::vector<std::string> endpoints{AllSpellPenetrationResource, spellPenetrationResource_};
                const auto bonus = level + resources_.modifierSetView(endpoints, conditions).total;
                if (bonus < std::numeric_limits<int>::min() || bonus > std::numeric_limits<int>::max())
                    throw std::overflow_error("spell penetration bonus is out of range");
                evaluation.spellPenetration = SpellPenetrationCheck{static_cast<int>(bonus), spell.spellResistanceType, spell.spellResistanceDescription};
            }
        }
        if (!castingAbility_) return;
        const auto abilityModifier = resources_.targetValue(std::string(resourceName(*castingAbility_)) + "Mod");
        if (evaluation.casterLevel)
        {
            const std::vector<std::string> endpoints{AllConcentrationResource, concentrationResource_};
            const long long base = static_cast<long long>(*evaluation.casterLevel) + abilityModifier;
            const auto bonus = [&](const std::vector<std::string> &activeConditions)
            {
                const auto total = base + resources_.modifierSetView(endpoints, activeConditions).total;
                if (total < std::numeric_limits<int>::min() || total > std::numeric_limits<int>::max())
                    throw std::overflow_error("concentration bonus is out of range");
                return static_cast<int>(total);
            };
            auto situational = conditions;
            situational.emplace_back("defensiveCasting");
            const int defensive = bonus(situational);
            situational.back() = "grappledCasting";
            evaluation.concentration = ConcentrationCheck{bonus(conditions), defensive, bonus(situational),
                15 + 2 * evaluation.effectiveSpellLevel};
        }
        if (spell.savingThrows.empty()) return;
        const auto modifiers = resources_.modifierSetView(saveDcResource_, conditions);
        const long long dc = 10LL + evaluation.effectiveSpellLevel + abilityModifier + modifiers.total;
        if (dc < std::numeric_limits<int>::min() || dc > std::numeric_limits<int>::max())
            throw std::overflow_error("spell save DC is out of range");
        evaluation.savingThrow = SpellSaveDifficulty{static_cast<int>(dc), spell.savingThrows};
    }

    void Spellcasting::requireCastingAbility(int level) const
    {
        if (level < 0 || level > 9) throw std::invalid_argument("invalid spell level");
        if (castingAbility_ && resources_.targetValue(resourceName(*castingAbility_)) < 10 + level)
            throw std::invalid_argument("casting ability score is too low for this spell level");
    }

    void Spellcasting::addToRepertoire(std::string_view spellId)
    {
        if (castingAbility_)
            if (const auto level = repertoireLevel(spellId)) requireCastingAbility(*level);
        repertoire_.addManual(spellId);
    }

    void Spellcasting::removeFromRepertoire(std::string_view spellId) { repertoire_.removeManual(spellId); }
    void Spellcasting::selectRepertoireSpell(RepertoireSelectionDefinition selection)
    {
        requireCastingAbility(selection.spellLevel);
        repertoire_.select(std::move(selection));
    }
    void Spellcasting::removeRepertoireSelection(RepertoireSelectionDefinition selection) { repertoire_.unselect(std::move(selection)); }

    bool Spellcasting::knowsSpell(std::string_view spellId) const
    {
        return repertoire_.knows(spellId);
    }

    CharacterClassType Spellcasting::spellListClass() const
    {
        return spellListClass_;
    }

    void Spellcasting::onSlotGroupRemoved(std::string_view) noexcept {}
}
