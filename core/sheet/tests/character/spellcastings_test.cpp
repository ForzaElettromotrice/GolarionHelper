#include "golarion/character/spellcastings.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/character/prepared_spellcasting.hpp"
#include "golarion/character/spontaneous_spellcasting.hpp"
#include "golarion/character/flexible_spellcasting.hpp"
#include "golarion/resource/resource_manager.hpp"

#include "../fixtures/advance_sheet.hpp"
#include "golarion/character/class_definition_manager.hpp"

#include "golarion/character/spell_cast_result_json.hpp"
#include <nlohmann/json.hpp>
#include <cassert>
#include <stdexcept>
#include <type_traits>

namespace
{
    template<typename Function> void rejects(Function function)
    {
        bool rejected = false;
        try { function(); }
        catch (const std::invalid_argument &) { rejected = true; }
        assert(rejected);
    }

    void checkSaveDifficulty()
    {
        using namespace golarion;
        ResourceManager resources;
        AbilityScore charisma{AbilityType::Charisma, 18};
        charisma.registerResources(resources);
        Spellcastings castings(resources);
        resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{"bloodline", "Test",
            SpellcastingMode::Spontaneous, CharacterClassType::Sorcerer, AbilityType::Charisma, "6"});
        resources.addToCollection(spellSlotsResource("bloodline"), SpellSlotGrant{"slots", "Test", {{5, 1}}});
        resources.addToCollection(repertoireGrantsResource("bloodline"), SpellRepertoireGrant{"known", "Test", {"fireball", "rayOfFrost", "mageArmor", "firefall"}});
        auto &casting = dynamic_cast<SpontaneousSpellcasting &>(castings.get("bloodline"));
        const SpellSlotId slot{"slots", 5, 0};
        const auto preview = [&] { return casting.validateConsumption(slot, {"fireball"}).savingThrow.value(); };
        assert(casting.validateConsumption(slot, {"fireball"}).spellPenetration->bonus == 6);
        assert(!casting.validateConsumption(slot, {"mageArmor"}).spellPenetration);
        const auto conditional = casting.validateConsumption(slot, {"firefall"}).spellPenetration.value();
        assert(conditional.resistance == SpellResistanceType::SeeText && !conditional.description.empty());
        resources.addModifier(AllSpellPenetrationResource, Modifier({ModifierType::Bonus, "Shared", "Test", BonusType::Competence, "2"}));
        resources.addModifier(spellPenetrationResource("bloodline"), Modifier({ModifierType::Bonus, "Class", "Test", BonusType::Competence, "3", "spell.fireball"}));
        const auto levelEndpoint = casterLevelResource("bloodline");
        const Modifier evocation({ModifierType::Bonus, "School", "Test", BonusType::Generic, "1", "school.evocation"});
        resources.addModifier(levelEndpoint, evocation);
        resources.addModifier(levelEndpoint, Modifier({ModifierType::Bonus, "Spell", "Test", BonusType::Generic, "2", "spell.fireball"}));
        assert(casting.validateConsumption(slot, {"fireball"}).casterLevel == 9);
        assert(casting.validateConsumption(slot, {"rayOfFrost"}).casterLevel == 7);
        resources.removeModifier(levelEndpoint, evocation.id());
        resources.addModifier(AllConcentrationResource, Modifier({ModifierType::Bonus, "Shared", "Test", BonusType::Competence, "2"}));
        resources.addModifier(concentrationResource("bloodline"), Modifier({ModifierType::Bonus, "Class", "Test", BonusType::Competence, "3", "spell.fireball"}));
        const auto fireball = *casting.validateConsumption(slot, {"fireball"}).concentration;
        assert(fireball.bonus == 15 && fireball.defensiveDC == 21);
        const auto ray = *casting.validateConsumption(slot, {"rayOfFrost"}).concentration;
        assert(ray.bonus == 12 && ray.defensiveDC == 15);
        assert(preview().dc == 17);
        assert(!casting.validateConsumption(slot, {"rayOfFrost"}).savingThrow);
        const auto endpoint = spellSaveDcResource("bloodline");
        const Modifier focus({ModifierType::Bonus, "Focus", "Test", BonusType::Generic, "1", "school.evocation"});
        resources.addModifier(endpoint, focus);
        resources.addModifier(endpoint, Modifier({ModifierType::Bonus, "Spell", "Test", BonusType::Generic, "2", "spell.fireball"}));
        resources.addModifier(endpoint, Modifier({ModifierType::Bonus, "Other", "Test", BonusType::Generic, "5", "school.illusion"}));
        assert(preview().dc == 20);
        resources.removeModifier(endpoint, focus.id());
        charisma.setBaseValue(16);
        assert(preview().dc == 18);
        resources.addToCollection(castingMetamagicGrantsResource("bloodline"), MetamagicGrant{"raise", "Test", MetamagicType::Heighten});
        const SpontaneousSpellConsumptionDefinition heightened{"fireball", {{MetamagicType::Heighten, "raise", HeightenMetamagicOptions{5}}}};
        assert(casting.validateConsumption(slot, heightened).savingThrow->dc == 20);
        const auto wire = spellCastResultToJson(casting.consume(slot, heightened));
        assert(wire.at("casterLevel") == 8);
        assert(wire.at("spellPenetration").at("bonus") == 11 && wire.at("spellPenetration").at("conditional") == false);
        assert(wire.at("concentration").at("bonus") == 14 && wire.at("concentration").at("defensiveDC") == 25);
        const auto &result = wire.at("savingThrow");
        assert(result.at("dc") == 20 && result.at("savingThrows").at(0).at("savingThrowType") == "REFLEX");
        assert(result.at("savingThrows").at(0).at("effect") == "HALF");

        resources.removeFromCollection(Spellcastings::Resource, "bloodline");
        const auto endpoints = resources.modifierResourceNames();
        assert(std::ranges::find(endpoints, endpoint) == endpoints.end());
        rejects([&] { resources.modifierTotal(endpoint); });
        resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{"bloodline", "Test",
            SpellcastingMode::Spontaneous, CharacterClassType::Sorcerer, AbilityType::Charisma});
        assert(resources.modifierSetView(endpoint, {"spell.fireball"}).total == 2);

        for (const auto mode : {SpellcastingMode::Prepared, SpellcastingMode::Flexible})
        {
            resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{"second", "Test", mode, CharacterClassType::Wizard, AbilityType::Charisma, "9"});
            resources.addToCollection(spellSlotsResource("second"), SpellSlotGrant{"slots", "Test", {{5, 1}}});
            auto &second = castings.get("second");
            second.addToRepertoire("fireball");
            if (mode == SpellcastingMode::Prepared)
            {
                auto &prepared = dynamic_cast<PreparedSpellcasting &>(second);
                prepared.prepare(slot, {"fireball"});
                const auto preview = prepared.validateConsumption(slot, {});
                assert(preview.spellPenetration->bonus == 11);
                assert(preview.savingThrow->dc == 16 && preview.casterLevel == 9 && preview.concentration->bonus == 14);
                assert(prepared.consume(slot).metamagic->savingThrow->dc == 16);
            }
            else
            {
                auto &flexible = dynamic_cast<FlexibleSpellcasting &>(second);
                resources.addToCollection(preparationSlotsResource("second"), SpellSlotGrant{"prepared", "Test", {{3, 1}}});
                const SpellSlotId prep{"prepared", 3, 0};
                flexible.prepare(prep, {"fireball"});
                const auto preview = flexible.validateConsumption(slot, {prep});
                assert(preview.spellPenetration->bonus == 11);
                assert(preview.savingThrow->dc == 16 && preview.casterLevel == 9 && preview.concentration->bonus == 14);
                assert(flexible.consume(slot, {prep}).metamagic->savingThrow->dc == 16);
            }
            resources.removeFromCollection(Spellcastings::Resource, "second");
        }
    }

    void checkSorcererCantripRequirement()
    {
        using namespace golarion;
        CharacterSheet sorcerer;
        test::advanceSheetFixture(sorcerer, CharacterClassType::Sorcerer);
        const auto casting = sorcerer.toView().spellcastings.castings.at(0);
        const auto quota = std::ranges::find_if(casting.repertoireDetails.quotas,
            [](const auto &entry) { return entry.remainingByLevel.contains(0); });
        assert(quota != casting.repertoireDetails.quotas.end());
        const auto hasPendingCantrip = [&] {
            return std::ranges::any_of(sorcerer.pendingChoices(), [](const auto &choice) {
                const auto *repertoire = std::get_if<RepertoireChoiceReference>(&choice.choiceReference);
                return repertoire && repertoire->spellLevel == 0 && choice.blocksAdvancement;
            });
        };
        sorcerer.setAbilityBaseValue(AbilityType::Charisma, 9);
        assert(!hasPendingCantrip());
        rejects([&] { sorcerer.selectRepertoireSpell(casting.id, {quota->grant.id, 0, "rayOfFrost"}); });
        sorcerer.setAbilityBaseValue(AbilityType::Charisma, 10);
        assert(hasPendingCantrip());
        sorcerer.selectRepertoireSpell(casting.id, {quota->grant.id, 0, "rayOfFrost"});
        sorcerer.setAbilityBaseValue(AbilityType::Charisma, 9);
        const auto lowCharisma = sorcerer.toSaveData();
        CharacterSheet lowCaster(lowCharisma, ClassDefinitionManager::instance());
        const auto retained = lowCaster.toView().spellcastings.castings.at(0).repertoire;
        assert(std::ranges::find(retained, "rayOfFrost") != retained.end());
        rejects([&] { lowCaster.castCantrip(casting.id, {"rayOfFrost"}); });
        lowCaster.setAbilityBaseValue(AbilityType::Charisma, 10);
        assert(lowCaster.previewCantrip(casting.id, {"rayOfFrost"}).casterLevel == 1);
        lowCaster.addExtraFeatSlot("combat");
        lowCaster.selectFeat("combat", "combatCasting");
        const auto check = *lowCaster.previewCantrip(casting.id, {"rayOfFrost"}).concentration;
        assert(check.bonus == 1 && check.defensiveBonus == 5 && check.grappledBonus == 5 && check.defensiveDC == 15);
        lowCaster.removeExtraFeatSlot("combat");
        assert(lowCaster.previewCantrip(casting.id, {"rayOfFrost"}).concentration->defensiveBonus == 1);
        lowCaster.addExtraFeatSlot("penetration");
        lowCaster.selectFeat("penetration", "spellPenetration");
        assert(lowCaster.previewCantrip(casting.id, {"rayOfFrost"}).spellPenetration->bonus == 3);
        lowCaster.removeExtraFeatSlot("penetration");
        const auto cantrip = lowCaster.castCantrip(casting.id, {"rayOfFrost"});
        assert(cantrip.metamagic->spellPenetration->bonus == 1);
        assert(!cantrip.effects.empty() && cantrip.metamagic->casterLevel == 1);
    }
}

int main()
{
    using namespace golarion;
    checkSaveDifficulty();
    checkSorcererCantripRequirement();
    static_assert(!std::is_copy_constructible_v<Spellcastings>);
    static_assert(!std::is_move_constructible_v<Spellcastings>);
    ResourceManager resources;
    const SpellcastingGrant wizard{"class.wizard", "Wizard", SpellcastingMode::Prepared, CharacterClassType::Wizard};
    const SpellSlotGrant slots{"base", "Class", {{3, 1}}};
    {
        Spellcastings castings(resources);
        assert(castings.toView().castings.empty());
        assert(CharacterSheet().toView().spellcastings.castings.empty());
        rejects([&] { castings.get("class.wizard"); });
        rejects([&] { Spellcastings duplicate(resources); });
        resources.addToCollection(Spellcastings::Resource, wizard);
        resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{"other", "Other", SpellcastingMode::Spontaneous, CharacterClassType::Wizard});
        resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{" flexible ", " Flexible ", SpellcastingMode::Flexible, CharacterClassType::Wizard});
        auto &prepared = dynamic_cast<PreparedSpellcasting &>(castings.get(" class.wizard "));
        auto &spontaneous = dynamic_cast<SpontaneousSpellcasting &>(castings.get("other"));
        auto &flexible = dynamic_cast<FlexibleSpellcasting &>(castings.get("flexible"));
        assert(prepared.slotPools().empty());
        assert(flexible.toView().preparationGroups.empty());
        resources.addToCollection(spellSlotsResource(wizard.id), slots);
        resources.addToCollection(spellSlotsResource("other"), slots);
        rejects([&] { prepared.prepare({"base", 3, 0}, {"fireball"}); });
        prepared.addToRepertoire("fireball");
        prepared.prepare({"base", 3, 0}, {"fireball"});
        prepared.consume({"base", 3, 0});
        rejects([&] { spontaneous.consume({"base", 3, 0}, {"fireball"}); });
        resources.addToCollection(repertoireQuotasResource("other"), SpellRepertoireQuota{"known", "Class", {{3, 1}}});
        spontaneous.selectRepertoireSpell({"known", 3, "fireball"});
        spontaneous.consume({"base", 3, 0}, {"fireball"});

        resources.addToCollection(spellSlotsResource("flexible"), slots);
        resources.addToCollection(preparationSlotsResource("flexible"), SpellSlotGrant{"prepared", "Preparazione", {{3, 1}}});
        flexible.addToRepertoire("fireball");
        flexible.prepare({"prepared", 3, 0}, {"fireball"});
        flexible.consume({"base", 3, 0}, {{"prepared", 3, 0}});
        const auto snapshot = castings.toView();
        assert(snapshot.castings.size() == 3);
        assert(snapshot.castings[0].id == wizard.id);
        assert(snapshot.castings[0].source == wizard.source);
        assert(snapshot.castings[0].mode == SpellcastingMode::Prepared);
        assert(snapshot.castings[0].repertoire == std::vector<std::string>{"fireball"});
        const auto &preparedView = std::get<PreparedSpellcastingView>(snapshot.castings[0].state);
        assert(preparedView.spellListClass == CharacterClassType::Wizard);
        assert(preparedView.groups[0].slots[0].state == PreparedSpellSlotState::Consumed);
        assert(preparedView.groups[0].slots[0].spellId == "fireball");
        assert(snapshot.castings[1].id == "flexible" && snapshot.castings[1].source == "Flexible");
        assert(snapshot.castings[1].mode == SpellcastingMode::Flexible);
        const auto &flexibleView = std::get<FlexibleSpellcastingView>(snapshot.castings[1].state);
        assert(flexibleView.preparationGroups[0].preparations[0].spellId == "fireball");
        assert(flexibleView.slotGroups[0].slots[0].state == SpontaneousSpellSlotState::Consumed);
        assert(snapshot.castings[2].id == "other" && snapshot.castings[2].mode == SpellcastingMode::Spontaneous);
        assert(std::get<SpontaneousSpellcastingView>(snapshot.castings[2].state).groups[0].slots[0].state == SpontaneousSpellSlotState::Consumed);

        // Updating capacity keeps the same casting and repertoire, but resets this group.
        resources.removeFromCollection(spellSlotsResource(wizard.id), "base");
        resources.addToCollection(spellSlotsResource(wizard.id), SpellSlotGrant{"base", "Wizard", {{3, 2}, {4, 1}}});
        assert(&castings.get(wizard.id) == &prepared);
        assert(prepared.toData().preparations.empty());
        assert(preparedView.groups[0].slots.size() == 1);
        assert(preparedView.groups[0].slots[0].state == PreparedSpellSlotState::Consumed);
        assert(std::get<PreparedSpellcastingView>(castings.toView().castings[0].state).groups[0].slots.size() == 3);
        prepared.prepare({"base", 3, 1}, {"fireball"});
        assert(spontaneous.toData().consumedSlots.size() == 1);
        rejects([&] { resources.addToCollection(Spellcastings::Resource, wizard); });
        rejects([&] { resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{" class.wizard ", "Other", SpellcastingMode::Flexible, CharacterClassType::Wizard}); });
        assert(&castings.get(wizard.id) == &prepared);

        for (auto bad : {SpellcastingGrant{" ", "Source", SpellcastingMode::Prepared, CharacterClassType::Wizard},
                         SpellcastingGrant{"bad", " ", SpellcastingMode::Prepared, CharacterClassType::Wizard},
                         SpellcastingGrant{"bad", "Source", static_cast<SpellcastingMode>(999), CharacterClassType::Wizard},
                         SpellcastingGrant{"bad", "Source", SpellcastingMode::Prepared, CharacterClassType::Fighter}})
            rejects([&] { resources.addToCollection(Spellcastings::Resource, bad); });
        rejects([&] { resources.addToCollection(Spellcastings::Resource, slots); });
        rejects([&] { castings.get("bad"); });
        rejects([&] { castings.get(" "); });
        rejects([&] { resources.removeFromCollection(Spellcastings::Resource, "missing"); });
        resources.addToCollection(Spellcastings::Resource, SpellcastingGrant{"bad", "Source", SpellcastingMode::Prepared, CharacterClassType::Wizard});

        // Failed nested construction preserves the existing endpoint and rolls back its own.
        resources.registerCollectionResource<int>(preparationSlotsResource("collision"), [](int) {}, [](std::string_view) {});
        const SpellcastingGrant collision{"collision", "Source", SpellcastingMode::Flexible, CharacterClassType::Wizard};
        rejects([&] { resources.addToCollection(Spellcastings::Resource, collision); });
        rejects([&] { castings.get("collision"); });
        rejects([&] { resources.addToCollection(spellSlotsResource("collision"), slots); });
        resources.addToCollection(preparationSlotsResource("collision"), 1);
        resources.unregisterCollectionResource(preparationSlotsResource("collision"));
        resources.addToCollection(Spellcastings::Resource, collision);

        resources.removeFromCollection(Spellcastings::Resource, " class.wizard ");
        assert(snapshot.castings[0].id == wizard.id && snapshot.castings[0].repertoire.size() == 1);
        for (const auto &entry : castings.toView().castings) assert(entry.id != wizard.id);
        rejects([&] { castings.get(wizard.id); });
        rejects([&] { resources.addToCollection(spellSlotsResource(wizard.id), slots); });
        resources.addToCollection(Spellcastings::Resource, wizard);
        auto &fresh = dynamic_cast<PreparedSpellcasting &>(castings.get(wizard.id));
        assert(fresh.slotPools().empty());
        resources.addToCollection(spellSlotsResource(wizard.id), slots);
        rejects([&] { fresh.prepare({"base", 3, 0}, {"fireball"}); });

        ResourceManager otherResources;
        Spellcastings other(otherResources);
        otherResources.addToCollection(Spellcastings::Resource, wizard);
        assert(other.get(wizard.id).slotPools().empty());
    }
    rejects([&] { resources.addToCollection(Spellcastings::Resource, wizard); });
    for (const auto id : {"class.wizard", "other", "flexible", "bad", "collision"})
    {
        rejects([&] { resources.addToCollection(spellSlotsResource(id), slots); });
        // Reconstructing all modes with a former ID verifies complete endpoint cleanup.
        { PreparedSpellcasting casting(resources, id, CharacterClassType::Wizard); }
        { SpontaneousSpellcasting casting(resources, id, CharacterClassType::Wizard); }
        { FlexibleSpellcasting casting(resources, id, CharacterClassType::Wizard); }
    }
    Spellcastings recreated(resources);
    resources.addToCollection(Spellcastings::Resource, wizard);
}
