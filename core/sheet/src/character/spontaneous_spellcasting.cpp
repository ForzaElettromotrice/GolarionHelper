#include "golarion/character/spontaneous_spellcasting.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <array>
#include <stdexcept>
#include <utility>

namespace golarion
{
    SpontaneousSpellcasting::SpontaneousSpellcasting(ResourceManager &resources, std::string_view castingId, CharacterClassType spellListClass, SpellLevelResolver resolveLevel, const SpellCatalog *catalog)
        : Spellcasting(resources, castingId, spellListClass, catalog, false), resources_(resources), exemptionsResource_(consumptionExemptionsResource(castingId)), resolveLevel_(std::move(resolveLevel))
    {
        resources_.registerCollectionResource<SpellConsumptionExemption>(exemptionsResource_,
            [this](SpellConsumptionExemption exemption)
            {
                exemption.id = normalize(exemption.id);
                exemption.source = normalize(exemption.source);
                if (!exemption.applies) throw std::invalid_argument("consumption exemption callback must not be empty");
                const auto id = exemption.id;
                if (!exemptions_.emplace(id, std::move(exemption)).second) throw std::invalid_argument("consumption exemption is already registered");
            },
            [this](std::string_view id)
            {
                if (!exemptions_.erase(normalize(id))) throw std::invalid_argument("consumption exemption is not registered");
            });
    }

    SpontaneousSpellcasting::~SpontaneousSpellcasting()
    {
        resources_.unregisterCollectionResource(exemptionsResource_);
    }


    MetamagicEvaluation SpontaneousSpellcasting::evaluateCantrip(const SpontaneousSpellConsumptionDefinition &definition) const
    {
        if (!hasAtWillCantrips())
            throw std::invalid_argument("casting does not grant at-will cantrips");
        const auto id = normalize(definition.spellId);
        if (!knowsSpell(id)) throw std::invalid_argument("cantrip is not in the repertoire");
        const auto &spell = spellDefinition(id);
        if (repertoireLevel(id) != 0)
            throw std::invalid_argument("at-will casting requires a level-zero spell");
        auto evaluation = metamagic().evaluate(MetamagicPhase::Casting, spell, 0, definition.metamagic);
        evaluateCastParameters(evaluation);
        if (evaluation.requiredSlotLevel != 0)
            throw std::invalid_argument("metamagic requires a spell slot");
        return evaluation;
    }

    MetamagicEvaluation SpontaneousSpellcasting::previewCantrip(const SpontaneousSpellConsumptionDefinition &definition)
    {
        auto evaluation = evaluateCantrip(definition);
        MetamagicRegistry::pay(evaluation.usageCosts, false);
        return evaluation;
    }

    SpellCastResult SpontaneousSpellcasting::castCantrip(const SpontaneousSpellConsumptionDefinition &definition)
    {
        auto evaluation = evaluateCantrip(definition);
        MetamagicRegistry::pay(evaluation.usageCosts, true);
        evaluation.usageCosts.clear();
        return exportCast(std::move(evaluation));
    }

    SpellCastResult SpontaneousSpellcasting::consume(const SpellSlotId &slot, const SpontaneousSpellConsumptionDefinition &definition)
    {
        return consumeImpl(slot, definition, true);
    }

    MetamagicEvaluation SpontaneousSpellcasting::validateConsumption(const SpellSlotId &slot, const SpontaneousSpellConsumptionDefinition &definition)
    {
        return std::move(*consumeImpl(slot, definition, false).metamagic);
    }

    SpellCastResult SpontaneousSpellcasting::consumeImpl(const SpellSlotId &slot, const SpontaneousSpellConsumptionDefinition &definition, bool commit)
    {
        const auto &[spellId, applications] = definition;
        const auto key = checkedCastingSlot(slot);
        if (consumedSlots_.contains(key)) throw std::invalid_argument("spell slot is already consumed");
        const auto id = normalize(spellId);
        if (!knowsSpell(id)) throw std::invalid_argument("spell is not in the repertoire");
        const auto &group = castingPool(key.groupId);
        if (group.allowedSpellIds && !group.allowedSpellIds->contains(id)) throw std::invalid_argument("spell is not allowed by the slot filter");
        const auto &spell = spellDefinition(id);
        std::optional<int> level;
        if (resolveLevel_) level = resolveLevel_(spellListClass(), group, id);
        else level = repertoireLevel(id);
        if (!level || *level < 0 || *level > 9) throw std::invalid_argument("spell level is unavailable or invalid");
        // Ordinary spontaneous casting is not conversion of a prepared spell.
        auto evaluation = metamagic().evaluate(MetamagicPhase::Casting, spell, *level, applications);
        evaluateCastParameters(evaluation);
        if (evaluation.requiredSlotLevel > key.spellLevel || evaluation.effectiveSpellLevel > 9)
            throw std::invalid_argument("spell exceeds available slot level");
        const std::array<SpellSlotId, 1> payment{key};
        const SpellConsumptionContext context{spellListClass(), spell, payment};
        bool preserve = false;
        for (const auto &[exemptionId, exemption] : exemptions_)
            if (exemption.applies(context)) { preserve = true; break; }
        auto updated = consumedSlots_;
        if (!preserve) updated.insert(key);
        MetamagicRegistry::pay(evaluation.usageCosts, commit);
        if (!commit) return {.effects = {}, .metamagic = std::move(evaluation)};
        evaluation.usageCosts.clear();
        consumedSlots_.swap(updated);
        return exportCast(std::move(evaluation));
    }

    void SpontaneousSpellcasting::clear(const SpellSlotId &slot)
    {
        consumedSlots_.erase(checkedCastingSlot(slot));
    }

    SpontaneousSpellSlotState SpontaneousSpellcasting::slotState(const SpellSlotId &slot) const
    {
        return consumedSlots_.contains(checkedCastingSlot(slot)) ? SpontaneousSpellSlotState::Consumed : SpontaneousSpellSlotState::Free;
    }

    void SpontaneousSpellcasting::onSlotGroupRemoved(std::string_view id) noexcept
    {
        std::erase_if(consumedSlots_, [id](const auto &slot) { return slot.groupId == id; });
    }

    SpontaneousSpellcastingData SpontaneousSpellcasting::toData() const
    {
        return {{consumedSlots_.begin(), consumedSlots_.end()}};
    }

    void SpontaneousSpellcasting::load(const SpontaneousSpellcastingData &data)
    {
        stageLoad(data)();
    }

    std::function<void()> SpontaneousSpellcasting::stageLoad(const SpontaneousSpellcastingData &data)
    {
        std::set<SpellSlotId> loaded;
        for (const auto &slot : data.consumedSlots)
            if (!loaded.insert(checkedCastingSlot(slot, true)).second) throw std::invalid_argument("duplicate consumed spell slot");
        return [this, loaded = std::move(loaded)]() mutable noexcept { consumedSlots_.swap(loaded); };
    }

    SpontaneousSpellcastingView SpontaneousSpellcasting::toView() const
    {
        SpontaneousSpellcastingView view{spellListClass(), {}};
        view.atWillCantrips = hasAtWillCantrips();
        view.metamagic = metamagic().toView();
        for (const auto &[id, grant] : slotPools())
        {
            SpontaneousSpellSlotGroupView group{grant, {}};
            for (const auto &[level, capacity] : grant.dailyCapacityByLevel)
                for (int index = 0; index < capacity; ++index)
                {
                    SpellSlotId slot{id, level, static_cast<std::size_t>(index)};
                    group.slots.push_back({slot, consumedSlots_.contains(slot) ? SpontaneousSpellSlotState::Consumed : SpontaneousSpellSlotState::Free});
                }
            view.groups.push_back(std::move(group));
        }
        return view;
    }
}
