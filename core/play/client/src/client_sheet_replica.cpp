#include "golarion/play/client_sheet_replica.hpp"

namespace golarion::play
{
    ClientSheetReplica::ClientSheetReplica(const CharacterSheetSaveData &data)
        : model_(data, ClassDefinitionManager::instance()), view(std::make_shared<const CharacterSheetView>(model_.toView())),
          pending(model_.pendingChoices()), modifierResources(model_.modifierResourceNames()),
          contributionResources(model_.contributionResourceNames()), expressionTargets(model_.expressionTargetNames()) {}

    int ClientSheetReplica::spellPreparationSlotCount(std::string_view castingId, const SpellSlotId &slot, const SpellPreparationDefinition &definition) const
    {
        const std::lock_guard lock(queryMutex_);
        return model_.spellPreparationSlotCount(castingId, slot, definition);
    }

    bool ClientSheetReplica::hasSpellConversions(std::string_view castingId) const
    {
        const std::lock_guard lock(queryMutex_);
        return model_.hasSpellConversions(castingId);
    }

    SpellCastPreview ClientSheetReplica::previewCantrip(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition) const
    {
        const std::lock_guard lock(queryMutex_);
        return model_.previewCantrip(castingId, definition);
    }

    SpellCastPreview ClientSheetReplica::previewFlexibleCantrip(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition) const
    {
        const std::lock_guard lock(queryMutex_);
        return model_.previewFlexibleCantrip(castingId, definition);
    }

    SpellCastPreview ClientSheetReplica::previewSpellConsumption(std::string_view castingId, const SpellSlotId &slot, const std::variant<PreparedSpellConsumptionDefinition, SpontaneousSpellConsumptionDefinition, FlexibleSpellConsumptionDefinition> &definition) const
    {
        const std::lock_guard lock(queryMutex_);
        return model_.previewSpellConsumption(castingId, slot, definition);
    }
}
