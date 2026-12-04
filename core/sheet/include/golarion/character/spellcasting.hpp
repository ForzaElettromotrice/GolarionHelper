#pragma once

#include "golarion/character/character_class_type.hpp"
#include "golarion/character/spell_slot_grant.hpp"
#include "golarion/character/metamagic.hpp"
#include "golarion/character/spell_cast_result.hpp"

#include "golarion/character/spell_repertoire.hpp"

#include <map>
#include <set>
#include <string>
#include <string_view>

namespace golarion
{
    class SpellCatalog;
    struct SpellDefinition;
    class ResourceManager;

    inline const std::string AllSpellPenetrationResource = "spellcasting.spellPenetration";
    std::string spellPenetrationResource(std::string_view castingId);
    inline const std::string AllConcentrationResource = "spellcasting.concentration";
    std::string concentrationResource(std::string_view castingId);
    std::string casterLevelResource(std::string_view castingId);
    std::string spellSaveDcResource(std::string_view castingId);
    std::string spellSlotsResource(std::string_view castingId);

    class Spellcasting
    {
    public:
        virtual ~Spellcasting() = 0;
        Spellcasting(const Spellcasting &) = delete;
        Spellcasting &operator=(const Spellcasting &) = delete;
        Spellcasting(Spellcasting &&) = delete;
        Spellcasting &operator=(Spellcasting &&) = delete;

        std::map<std::string, SpellSlotGrant> slotPools() const;
        void addToRepertoire(std::string_view spellId);
        void removeFromRepertoire(std::string_view spellId);
        void selectRepertoireSpell(RepertoireSelectionDefinition selection);
        void removeRepertoireSelection(RepertoireSelectionDefinition selection);
        virtual MetamagicUsagePools usagePools() const;

    protected:
        explicit Spellcasting(ResourceManager &resources, std::string_view castingId, CharacterClassType spellListClass, const SpellCatalog *catalog = nullptr, bool allowManualRepertoire = true);
        const SpellDefinition &spellDefinition(std::string_view id) const;
        SpellSlotId checkedCastingSlot(const SpellSlotId &slot, bool restoring = false) const;
        SpellSlotGrant castingPool(std::string_view groupId) const;
        void evaluateCastParameters(MetamagicEvaluation &evaluation) const;
        void requireCastingAbility(int level) const;
        bool hasAtWillCantrips() const;
        SpellCastResult exportCast(MetamagicEvaluation evaluation);
        std::optional<int> repertoireLevel(std::string_view id) const { return repertoire_.castingLevel(id); }
        bool knowsSpell(std::string_view spellId) const;
        CharacterClassType spellListClass() const;
        const MetamagicRegistry &metamagic() const { return metamagic_; }
        virtual void onSlotGroupRemoved(std::string_view id) noexcept;

    private:
        friend class Spellcastings;
        void grantSlots(SpellSlotGrant grant);
        void revokeSlots(std::string_view id);

        const SpellCatalog *catalog_;
        ResourceManager &resources_;
        std::string slotsResource_;
        std::string cantripsResource_;
        std::string saveDcResource_;
        std::string casterLevelResource_;
        std::string concentrationResource_;
        std::string spellPenetrationResource_;
        std::optional<std::string> casterLevelExpression_;
        CharacterClassType spellListClass_;
        std::optional<AbilityType> castingAbility_;
        SpellRepertoire repertoire_;
        std::map<std::string, SpellSlotGrant> slotPools_;
        MetamagicRegistry metamagic_;
    };
}
