#include "golarion/character/spellcastings.hpp"
#include "golarion/character/prepared_spellcasting.hpp"
#include "golarion/character/spontaneous_spellcasting.hpp"
#include "golarion/character/flexible_spellcasting.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <stdexcept>
#include <algorithm>
#include <utility>

namespace golarion
{
    Spellcastings::Spellcastings(ResourceManager &resources, const SpellCatalog *catalog) : catalog_(catalog), resources_(resources)
    {
        resources_.registerCollectionResource<SpellcastingGrant>(Resource,
            [this](SpellcastingGrant entry) { grant(std::move(entry)); },
            [this](std::string_view id) { revoke(id); });
        try
        {
            resources_.registerCollectionResource<std::shared_ptr<MetamagicUsagePool>>(UsagePoolsResource,
                [this](std::shared_ptr<MetamagicUsagePool> pool)
                {
                    if (!pool) throw std::invalid_argument("metamagic source pool must not be null");
                    const auto existing = usagePools();
                    if (const auto found = existing.find(pool->id()); found != existing.end() && found->second != pool)
                        throw std::invalid_argument("conflicting metamagic pool identities");
                    const auto id = pool->id();
                    if (!sourcePools_.emplace(id, std::move(pool)).second) throw std::invalid_argument("metamagic source pool is already registered");
                },
                [this](std::string_view id)
                {
                    if (!sourcePools_.erase(normalize(id))) throw std::invalid_argument("metamagic source pool is not registered");
                });
        }
        catch (...) { resources_.unregisterCollectionResource(Resource); throw; }
        try
        {
            resources_.registerCollectionResource<ArcaneFailureRule>(ArcaneFailureRulesResource, [this](ArcaneFailureRule rule) {
                rule.validate();
                const auto id = normalize(rule.id);
                if (!failureRules_.emplace(id, std::move(rule)).second) throw std::invalid_argument("duplicate arcane failure rule");
            }, [this](std::string_view id) {
                if (!failureRules_.erase(normalize(id))) throw std::invalid_argument("unknown arcane failure rule");
            });
        }
        catch (...)
        {
            resources_.unregisterCollectionResource(UsagePoolsResource);
            resources_.unregisterCollectionResource(Resource);
            throw;
        }
        try
        {
            resources_.registerScopedModifierResource(AllConcentrationResource);
            try { resources_.registerScopedModifierResource(AllSpellPenetrationResource); }
            catch (...) { resources_.releaseScopedModifierResource(AllConcentrationResource); throw; }
        }
        catch (...)
        {
            resources_.unregisterCollectionResource(ArcaneFailureRulesResource);
            resources_.unregisterCollectionResource(UsagePoolsResource);
            resources_.unregisterCollectionResource(Resource);
            throw;
        }
    }

    Spellcastings::~Spellcastings()
    {
        resources_.releaseScopedModifierResource(AllSpellPenetrationResource);
        resources_.releaseScopedModifierResource(AllConcentrationResource);
        resources_.unregisterCollectionResource(ArcaneFailureRulesResource);
        resources_.unregisterCollectionResource(UsagePoolsResource);
        resources_.unregisterCollectionResource(Resource);
    }

    void ArcaneFailureRule::validate() const
    {
        if (armorCategory) armorProficiencyId(*armorCategory);
        if (castingClass) characterClassId(*castingClass);
        if (contributionId) normalize(*contributionId);
        switch (operation)
        {
        case ArcaneFailureOperation::Contribution:
            if (points >= 0 && points <= 100 && !contributionId) return;
            break;
        case ArcaneFailureOperation::Adjustment:
            if (points >= -100 && points <= 100) return;
            break;
        case ArcaneFailureOperation::Exemption:
            if (points == 0) return;
            break;
        }
        throw std::invalid_argument("invalid arcane failure rule");
    }

    int Spellcastings::arcaneFailurePercent(std::string_view castingId, const MetamagicEvaluation &evaluation) const
    {
        const auto &entry = entries_.at(normalize(castingId));
        const auto &spell = entry.casting->spellDefinition(evaluation.spellId);
        if (!spell.components.contains(SpellComponentType::Somatic) ||
            std::ranges::find(evaluation.applications, MetamagicType::Still, &MetamagicApplication::type) != evaluation.applications.end())
            return 0;

        return somaticFailurePercent(entry.grant.spellListClass);
    }

    int Spellcastings::somaticFailurePercent(CharacterClassType castingClass) const
    {
        switch (castingClass)
        {
        case CharacterClassType::Arcanist: case CharacterClassType::Bard: case CharacterClassType::Bloodrager:
        case CharacterClassType::Magus: case CharacterClassType::Skald: case CharacterClassType::Sorcerer:
        case CharacterClassType::Summoner: case CharacterClassType::UnchainedSummoner: case CharacterClassType::Witch:
        case CharacterClassType::Wizard: break;
        default: return 0;
        }
        const auto applies = [&](const ArcaneFailureRule &rule) {
            return !rule.castingClass || *rule.castingClass == castingClass;
        };
        long long total = 0;
        for (const auto &[id, rule] : failureRules_)
        {
            if (!applies(rule)) continue;
            if (rule.operation != ArcaneFailureOperation::Contribution)
            {
                if (rule.armorCategory || rule.contributionId) continue;
                if (rule.operation == ArcaneFailureOperation::Exemption) return 0;
                total += rule.points;
                continue;
            }
            long long points = rule.points;
            for (const auto &[otherId, adjustment] : failureRules_)
            {
                if (!applies(adjustment) || (!adjustment.armorCategory && !adjustment.contributionId)
                    || (adjustment.armorCategory && adjustment.armorCategory != rule.armorCategory)
                    || (adjustment.contributionId && *adjustment.contributionId != id)) continue;
                if (adjustment.operation == ArcaneFailureOperation::Exemption) { points = 0; break; }
                if (adjustment.operation == ArcaneFailureOperation::Adjustment) points += adjustment.points;
            }
            total += std::max(0LL, points);
        }
        return static_cast<int>(std::clamp(total, 0LL, 100LL));
    }

    void Spellcastings::grant(SpellcastingGrant entry)
    {
        entry.id = normalize(entry.id);
        entry.source = normalize(entry.source);
        if (entries_.contains(entry.id)) throw std::invalid_argument("spellcasting is already granted");
        std::unique_ptr<Spellcasting> casting;
        switch (entry.mode)
        {
        case SpellcastingMode::Prepared:
            casting = std::make_unique<PreparedSpellcasting>(resources_, entry.id, entry.spellListClass, PreparedSpellcasting::SpellLevelResolver{}, catalog_);
            break;
        case SpellcastingMode::Spontaneous:
            casting = std::make_unique<SpontaneousSpellcasting>(resources_, entry.id, entry.spellListClass, SpontaneousSpellcasting::SpellLevelResolver{}, catalog_);
            break;
        case SpellcastingMode::Flexible:
            casting = std::make_unique<FlexibleSpellcasting>(resources_, entry.id, entry.spellListClass, FlexibleSpellcasting::SpellLevelResolver{}, catalog_);
            break;
        default:
            throw std::invalid_argument("invalid spellcasting mode");
        }
        const auto id = entry.id;
        casting->castingAbility_ = entry.castingAbility;
        if (entry.casterLevelExpression)
        {
            auto expression = normalize(*entry.casterLevelExpression);
            resources_.registerScopedModifierResource(casting->casterLevelResource_);
            try { resources_.registerScopedModifierResource(casting->spellPenetrationResource_); }
            catch (...) { resources_.releaseScopedModifierResource(casting->casterLevelResource_); throw; }
            casting->casterLevelExpression_ = std::move(expression);
        }
        entries_.emplace(id, Entry{std::move(entry), std::move(casting)});
    }

    void Spellcastings::revoke(std::string_view id)
    {
        if (!entries_.erase(normalize(id))) throw std::invalid_argument("spellcasting is not granted");
    }

    Spellcasting &Spellcastings::get(std::string_view id)
    {
        const auto found = entries_.find(normalize(id));
        if (found == entries_.end()) throw std::invalid_argument("spellcasting is not granted");
        return *found->second.casting;
    }

    SpellcastingsData Spellcastings::toData() const
    {
        SpellcastingsData data;
        data.metamagicUses.emplace();
        for (const auto &[id, pool] : usagePools())
            if (!pool->isExternallyOwned()) data.metamagicUses->emplace(id, pool->remaining());
        for (const auto &[id, entry] : entries_)
        {
            SpellcastingData saved{id, entry.casting->repertoire_.knownIds(), {}};
            switch (entry.grant.mode)
            {
            case SpellcastingMode::Prepared: saved.state = static_cast<const PreparedSpellcasting &>(*entry.casting).toData(); break;
            case SpellcastingMode::Spontaneous: saved.state = static_cast<const SpontaneousSpellcasting &>(*entry.casting).toData(); break;
            case SpellcastingMode::Flexible: saved.state = static_cast<const FlexibleSpellcasting &>(*entry.casting).toData(); break;
            }
            saved.repertoireData = entry.casting->repertoire_.toData();
            data.castings.push_back(std::move(saved));
        }
        return data;
    }

    SpellcastingsView Spellcastings::toView() const
    {
        SpellcastingsView view;
        for (const auto &[id, pool] : usagePools()) view.metamagicPools.push_back({id, pool->remaining()});
        for (const auto &[id, entry] : entries_)
        {
            SpellcastingView casting{id, entry.grant.source, entry.grant.mode, entry.casting->repertoire_.knownIds(), {}};
            switch (entry.grant.mode)
            {
            case SpellcastingMode::Prepared: casting.state = static_cast<const PreparedSpellcasting &>(*entry.casting).toView(); break;
            case SpellcastingMode::Spontaneous: casting.state = static_cast<const SpontaneousSpellcasting &>(*entry.casting).toView(); break;
            case SpellcastingMode::Flexible: casting.state = static_cast<const FlexibleSpellcasting &>(*entry.casting).toView(); break;
            }
            casting.castingAbility = entry.grant.castingAbility;
            if (casting.castingAbility) casting.castingAbilityScore = resources_.targetValue(resourceName(*casting.castingAbility));
            casting.somaticFailurePercent = somaticFailurePercent(entry.grant.spellListClass);
            if (casting.castingAbility) casting.saveDcModifiers = resources_.modifierSetView(entry.casting->saveDcResource_);
            if (entry.casting->casterLevelExpression_)
            {
                if (casting.castingAbility) casting.concentrationModifiers = resources_.modifierSetView(
                    std::vector<std::string>{AllConcentrationResource, entry.casting->concentrationResource_});
                casting.spellPenetrationModifiers = resources_.modifierSetView(
                    std::vector<std::string>{AllSpellPenetrationResource, entry.casting->spellPenetrationResource_});
                casting.baseCasterLevel = resources_.evaluateExpression(*entry.casting->casterLevelExpression_);
                casting.casterLevelModifiers = resources_.modifierSetView(entry.casting->casterLevelResource_);
            }
            casting.repertoireDetails = entry.casting->repertoire_.toView();
            view.castings.push_back(std::move(casting));
        }
        return view;
    }

    void Spellcastings::load(const SpellcastingsData &data)
    {
        std::vector<std::pair<std::shared_ptr<MetamagicUsagePool>, int>> poolUpdates;
        if (data.metamagicUses)
        {
            auto pools = usagePools();
            // Linked balances belong to the source's save data, never to this container.
            std::erase_if(pools, [](const auto &entry) { return entry.second->isExternallyOwned(); });
            if (pools.size() != data.metamagicUses->size()) throw std::invalid_argument("saved metamagic pools do not match sources");
            for (const auto &[id, remaining] : *data.metamagicUses)
            {
                const auto found = pools.find(id);
                if (found == pools.end() || remaining < 0) throw std::invalid_argument("invalid saved metamagic pool");
                poolUpdates.emplace_back(found->second, remaining);
            }
        }
        std::set<std::string> ids;
        std::vector<std::function<void()>> commits;
        for (const auto &saved : data.castings)
        {
            const auto id = normalize(saved.id);
            if (!ids.insert(id).second) throw std::invalid_argument("duplicate spellcasting ID");
            auto &casting = get(id);
            auto repertoire = saved.repertoireData.value_or(SpellRepertoireData{});
            if (!saved.repertoireData)
            {
                if (dynamic_cast<SpontaneousSpellcasting *>(&casting)) repertoire.unassignedSpellIds = saved.repertoire;
                else repertoire.manualSpellIds = saved.repertoire;
            }
            repertoire = casting.repertoire_.validatedData(std::move(repertoire));
            // Validate against the restored repertoire, then restore the live one until commit.
            casting.repertoire_.swapData(repertoire);
            std::function<void()> commit;
            try
            {
                commit = std::visit([&](const auto &state) -> std::function<void()>
                {
                    using Data = std::decay_t<decltype(state)>;
                    using Casting = std::conditional_t<std::is_same_v<Data, PreparedSpellcastingData>, PreparedSpellcasting,
                        std::conditional_t<std::is_same_v<Data, SpontaneousSpellcastingData>, SpontaneousSpellcasting, FlexibleSpellcasting>>;
                    auto *typed = dynamic_cast<Casting *>(&casting);
                    if (!typed) throw std::invalid_argument("saved spellcasting mode does not match its grant");
                    return typed->stageLoad(state);
                }, saved.state);
            }
            catch (...)
            {
                casting.repertoire_.swapData(repertoire);
                throw;
            }
            casting.repertoire_.swapData(repertoire);
            commits.push_back([&casting, repertoire = std::move(repertoire), commit = std::move(commit)]() mutable
            {
                casting.repertoire_.swapData(repertoire);
                commit();
            });
        }
        if (ids.size() != entries_.size()) throw std::invalid_argument("save is missing a granted spellcasting");
        // Every staged operation now consists only of non-throwing swaps. Never pay source uses here.
        for (auto &commit : commits) commit();
        for (const auto &[pool, remaining] : poolUpdates) pool->reset(remaining);
    }

    MetamagicUsagePools Spellcastings::usagePools() const
    {
        auto pools = sourcePools_;
        for (const auto &[id, entry] : entries_)
            for (const auto &[poolId, pool] : entry.casting->usagePools())
                collectMetamagicPool(pools, {poolId, 1, pool});
        return pools;
    }
    std::vector<PendingChoice> Spellcastings::pendingChoices() const
    {
        std::vector<PendingChoice> result;
        for (const auto &casting : toView().castings)
        {
            for (const auto &quota : casting.repertoireDetails.quotas)
                for (const auto &[level, remaining] : quota.remainingByLevel)
                    if (remaining > 0 && (!casting.castingAbility || casting.castingAbilityScore >= 10 + level))
                        result.push_back({RepertoireChoiceReference{casting.id, quota.grant.id, level}, "Scegli un incantesimo per il repertorio", static_cast<std::size_t>(remaining), true});
            if (const auto *prepared = std::get_if<PreparedSpellcastingView>(&casting.state))
                for (const auto &group : prepared->groups)
                    for (const auto &slot : group.slots)
                        if (slot.state == PreparedSpellSlotState::Free)
                            result.push_back({PreparedSpellChoiceReference{casting.id, slot.slot}, "Prepara un incantesimo", 1, false});
            if (const auto *flexible = std::get_if<FlexibleSpellcastingView>(&casting.state))
                for (const auto &group : flexible->preparationGroups)
                    for (const auto &preparation : group.preparations)
                        if (!preparation.spellId)
                            result.push_back({FlexiblePreparationChoiceReference{casting.id, preparation.preparationId}, "Seleziona un incantesimo da preparare", 1, false});
        }
        return result;
    }

}
