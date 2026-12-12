#pragma once

#include "golarion/character/character_sheet.hpp"

#include <memory>
#include <mutex>

namespace golarion::play
{
    // One confirmed version of an open sheet. Readers cannot edit the replica.
    class ClientSheetReplica final
    {
        mutable CharacterSheet model_;
        mutable std::mutex queryMutex_;

    public:
        explicit ClientSheetReplica(const CharacterSheetSaveData &data);
        const std::optional<CharacterImage> &portrait() const { return model_.portrait(); }
        const std::optional<CharacterImage> &token() const { return model_.token(); }

        const std::shared_ptr<const CharacterSheetView> view;
        const std::vector<PendingChoice> pending;
        const std::vector<std::string> modifierResources, contributionResources, expressionTargets;

        int spellPreparationSlotCount(std::string_view castingId, const SpellSlotId &slot, const SpellPreparationDefinition &definition) const;
        bool hasSpellConversions(std::string_view castingId) const;
        SpellCastPreview previewCantrip(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition) const;
        int cantripFailurePercent(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition) const { return previewCantrip(castingId, definition).failurePercent; }
        SpellCastPreview previewFlexibleCantrip(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition) const;
        int flexibleCantripFailurePercent(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition) const { return previewFlexibleCantrip(castingId, definition).failurePercent; }
        SpellCastPreview previewSpellConsumption(std::string_view castingId, const SpellSlotId &slot, const std::variant<PreparedSpellConsumptionDefinition, SpontaneousSpellConsumptionDefinition, FlexibleSpellConsumptionDefinition> &definition) const;
        int validateSpellConsumption(std::string_view castingId, const SpellSlotId &slot, const std::variant<PreparedSpellConsumptionDefinition, SpontaneousSpellConsumptionDefinition, FlexibleSpellConsumptionDefinition> &definition) const { return previewSpellConsumption(castingId, slot, definition).failurePercent; }
    };
}
