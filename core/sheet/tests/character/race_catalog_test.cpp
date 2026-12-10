#include "race_catalog_fixture.hpp"
#include "../fixtures/advance_sheet.hpp"
#include "../fixtures/class_definition.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/character/race_definition_catalog.hpp"
#include "golarion/character/race_definition_manager.hpp"
#include "golarion/persistence/json.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <set>

namespace
{
    using namespace golarion;
    constexpr std::string_view Marker = "Ehi, appena hai tempo vedi di correggermi se necessario!";

    void checkReminders(const nlohmann::json &value)
    {
        if (value.is_object() && value.value("type", "") == "reminder")
            assert(value.at("message").get<std::string>().ends_with(Marker));
        if (value.is_object() || value.is_array())
            for (const auto &child : value) checkReminders(child);
    }

    void exerciseChoices(CharacterSheet &sheet, const RacialElementDefinition &element)
    {
        for (const auto &choice : element.choices)
            for (std::size_t start = 0; start < choice.options.size(); ++start)
            {
                std::vector<std::string> selected;
                for (std::size_t index = 0; index < choice.selectionCount; ++index)
                    selected.push_back(choice.options[(start + index) % choice.options.size()].id);
                sheet.setRacialChoice(element.id, choice.id, selected);
                static_cast<void>(sheet.toView());
            }
    }

    void checkAdaro()
    {
        CharacterSheet sheet;
        const auto baseline = sheet.toView();
        sheet.setRace("adaro");
        const auto view = sheet.toView();
        const auto &subtype = view.creatureClassification.subtypes.begin()->second;
        assert(subtype.creatureType == CreatureType::MonstrousHumanoid && subtype.creatureSubtype == CreatureSubtype::Aquatic);
        assert(subtype.scope == CreatureClassificationScope::Actual);
        assert(view.senses.at(SenseType::Blindsense).at(0).rangeUnits == 6);
        assert(view.senses.at(SenseType::Darkvision).at(0).rangeUnits == 12);
        assert(view.senses.contains(SenseType::LowLightVision));
        const auto &scents = view.senses.at(SenseType::Scent);
        assert(scents.size() == 2);
        for (const int distance : {36, 1056})
        {
            const auto scent = std::ranges::find(scents, distance, &SenseGrant::rangeUnits);
            assert(scent != scents.end() && scent->condition.has_value());
        }
        for (const auto &[type, speed] : {std::pair{MovementType::Land, 2}, std::pair{MovementType::Swim, 10}})
        {
            const auto movement = std::ranges::find(view.movement.grants, type, &MovementGrantView::type);
            assert(movement != view.movement.grants.end() && movement->baseUnits == speed);
        }
        const auto bite = std::ranges::find(view.strikes.strikes, "Morso", &StrikeView::name);
        assert(bite != view.strikes.strikes.end() && bite->naturalAttackClassification == NaturalAttackClassification::Primary);
        const auto frenzy = view.enhancements.groups.at(0);
        assert(frenzy.name == "Frenesia della pioggia" && !frenzy.active);
        const auto ability = [](const CharacterSheetView &v, AbilityType type) {
            return std::ranges::find(v.abilities, type, &AbilityView::type)->totalValue;
        };
        const auto will = [](const CharacterSheetView &v) {
            return std::ranges::find(v.savingThrows.savingThrows, SavingThrowType::Will, &SavingThrowView::type)->abilityOptions.at(0).totalValue;
        };
        const auto armor = [](const CharacterSheetView &v) {
            const auto &values = v.armorClass.abilityOptions.at(0).values;
            return std::ranges::find(values, ArmorClassType::Normal, &ArmorClassValueView::type)->totalValue;
        };
        for (auto type : {AbilityType::Strength, AbilityType::Dexterity, AbilityType::Constitution})
            assert(ability(view, type) == ability(baseline, type) + 2);
        assert(ability(view, AbilityType::Intelligence) == ability(baseline, AbilityType::Intelligence) - 2);
        const auto &armorValues = view.armorClass.abilityOptions.at(0).values;
        for (const auto &value : armorValues)
            assert(value.modifiers.permanentTotal == (value.type == ArmorClassType::Touch ? 0 : 2));
        for (const auto *id : {"common", "aquan"})
            assert(std::ranges::find(view.languages.spoken, id, &LanguageView::id) != view.languages.spoken.end());
        const auto swim = std::ranges::find(view.skills.skills, SkillType::Swim, &SkillView::type);
        assert(swim != view.skills.skills.end() && swim->modifiers.conditionalTotals.at(0).value == 8);
        sheet.setEnhancementGroupActive(frenzy.id, true);
        const auto active = sheet.toView();
        assert(ability(active, AbilityType::Strength) == ability(view, AbilityType::Strength) + 2);
        assert(ability(active, AbilityType::Constitution) == ability(view, AbilityType::Constitution) + 2);
        assert(will(active) == will(view) + 1 && armor(active) == armor(view) - 2);
        CharacterSheet restored(sheet.toSaveData(), ClassDefinitionManager::instance());
        assert(restored.toView().enhancements.groups.at(0).active);
        sheet.setEnhancementGroupActive(frenzy.id, false);
        const auto inactive = sheet.toView();
        assert(ability(inactive, AbilityType::Strength) == ability(view, AbilityType::Strength));
        assert(ability(inactive, AbilityType::Constitution) == ability(view, AbilityType::Constitution));
        assert(will(inactive) == will(view) && armor(inactive) == armor(view));
        sheet.clearRace();
        const auto cleared = sheet.toView();
        assert(cleared.creatureClassification.subtypes.empty() && cleared.senses.empty());
        assert(cleared.enhancements.groups.empty());
    }

    void checkAndroid()
    {
        CharacterSheet sheet;
        sheet.addEnhancementGroup({"moraleTest", "Ira", {
            ModifierEffectDefinition{"strength", "str", "Forza", ModifierType::Bonus, BonusType::Morale, "2"},
            ModifierEffectDefinition{"penalty", "str", "Penalità", ModifierType::Penalty, std::nullopt, "1"},
            ModifierEffectDefinition{"situational", "str", "Situazionale", ModifierType::Bonus, BonusType::Morale, "4", "In combattimento"}
        }});
        const auto before = sheet.toView().abilities.front();
        sheet.setRace("android");
        const auto base = sheet.toView();
        const auto &strength = base.abilities.front();
        assert(strength.totalValue == before.totalValue - 2 && strength.modifiers.permanentTotal == -1);
        assert(strength.modifiers.conditionalTotals.empty());
        for (const auto &modifier : strength.modifiers.modifiers)
            if (modifier.bonusType == BonusType::Morale)
                assert(!modifier.active && modifier.excludedBy && modifier.excludedBy->find("Privo di Emozioni") != std::string::npos);
        assert(std::ranges::any_of(base.creatureClassification.types, [](const auto &entry) {
            return entry.second.creatureType == CreatureType::Construct && entry.second.scope == CreatureClassificationScope::CountsAs;
        }));
        assert(base.creatureClassification.subtypes.size() == 1);
        const auto &subtype = base.creatureClassification.subtypes.begin()->second;
        assert(subtype.creatureType == CreatureType::Humanoid && subtype.creatureSubtype == CreatureSubtype::Android);
        assert(subtype.scope == CreatureClassificationScope::Actual);
        assert(base.specialDefenses.immunities.size() == 6);
        for (const auto &save : base.savingThrows.savingThrows)
        {
            assert(save.modifiers.permanentTotal == 0);
            assert(save.modifiers.conditionalTotals.at(0).value == 4);
        }
        assert(base.senses.at(SenseType::Darkvision).at(0).rangeUnits == 12);
        assert(base.senses.contains(SenseType::LowLightVision));
        const auto hasSurge = [](const CharacterSheetView &view) {
            for (const auto &category : view.actions.categories)
                for (const auto &action : category.actions)
                    if (action.categoryId == "race.android" && action.effectiveCost == ActionCost::Immediate)
                        return true;
            return false;
        };
        assert(hasSurge(base));
        sheet.selectAlternateRacialFeature("android.alternate.repairing-nanites");
        assert(!hasSurge(sheet.toView()));
        sheet.removeAlternateRacialFeature("android.alternate.repairing-nanites");
        assert(hasSurge(sheet.toView()));
        sheet.clearRace();
        const auto cleared = sheet.toView();
        assert(cleared.abilities.front().totalValue == before.totalValue);
        assert(cleared.abilities.front().modifiers.conditionalTotals.at(0).value == before.modifiers.conditionalTotals.at(0).value);
        assert(cleared.specialDefenses.immunities.empty() && !hasSurge(cleared));
    }

    void checkAphorite()
    {
        CharacterSheet sheet;
        sheet.setRace("aphorite");
        sheet.setRacialChoice("aphorite.base.languages", "startingLanguage", {"infernal"});
        sheet.setRacialChoice("aphorite.base.skilled", "craft", {"bows"});
        const auto initial = sheet.toView();
        assert(initial.grantedSpells.at(0).spellId == "protectionFromChaos");
        assert(initial.grantedSpells.at(0).remaining == 1);
        assert(initial.languages.spoken.size() == 2);
        const auto craftBonus = [](const CharacterSheetView &view) {
            const auto skill = std::ranges::find(view.skills.skills, "skill.craft.bows", &SkillView::resourceName);
            assert(skill != view.skills.skills.end());
            return skill->modifiers.permanentTotal;
        };
        assert(craftBonus(initial) == 2);
        sheet.selectAlternateRacialFeature("aphorite.alternate.planar-envoy");
        sheet.setRacialChoice("aphorite.alternate.planar-envoy", "startingLanguage", {"terran"});
        const auto envoy = sheet.toView();
        assert(craftBonus(envoy) == 0 && envoy.languages.spoken.size() == 2);
        assert(std::ranges::find(envoy.languages.spoken, "terran", &LanguageView::id) != envoy.languages.spoken.end());
        sheet.removeAlternateRacialFeature("aphorite.alternate.planar-envoy");
        const auto restored = sheet.toView();
        assert(craftBonus(restored) == 2);
        assert(std::ranges::find(restored.languages.spoken, "infernal", &LanguageView::id) != restored.languages.spoken.end());
        const auto group = initial.enhancements.groups.at(0);
        assert(!group.active && group.name == "Polvere cristallina");
        const auto dustActions = [](const CharacterSheetView &view) {
            const auto group = std::ranges::find(view.actions.categories, "race.aphorite", &ActionCategoryView::id);
            assert(group != view.actions.categories.end());
            return group->actions.size();
        };
        assert(dustActions(initial) == 1);
        sheet.setEnhancementGroupActive(group.id, true);
        assert(dustActions(sheet.toView()) == 2);
        sheet.setEnhancementGroupActive(group.id, false);
        assert(dustActions(sheet.toView()) == 1);
        sheet.selectAlternateRacialFeature("aphorite.alternate.share-knowledge");
        const auto shared = sheet.toView();
        const auto &resistance = shared.specialDefenses.energyResistances.at(0);
        assert(resistance.energy == DamageType::Electricity && resistance.effectiveValue == 5);
        for (const auto &save : shared.savingThrows.savingThrows)
        {
            assert(save.modifiers.conditionalTotals.size() == 1);
            const auto &bonus = save.modifiers.conditionalTotals.at(0);
            assert(bonus.condition == "Contro veleni" && bonus.value == 2);
        }
        sheet.selectAlternateRacialFeature("aphorite.alternate.urban-memories");
        const auto urban = sheet.toView();
        assert(urban.grantedSpells.size() == 1 && urban.grantedSpells.at(0).spellId == "urbanGrace");
        sheet.removeAlternateRacialFeature("aphorite.alternate.urban-memories");
        assert(sheet.toView().grantedSpells.at(0).spellId == "protectionFromChaos");
    }

    void checkOtherRaceExamples()
    {
        CharacterSheet sheet;
        sheet.setRace("centaur");
        auto view = sheet.toView();
        assert(view.carryingCapacity.bodyType == CarryingBodyType::Quadruped);
        assert(view.carryingCapacity.size == SizeCategory::Large);
        assert(view.movement.grants.front().baseUnits == 10);
        sheet.setRace("drider");
        view = sheet.toView();
        assert(view.specialDefenses.spellResistances.front().effectiveValue == 11);
        const auto climb = std::ranges::find(view.skills.skills, SkillType::Climb, &SkillView::type);
        assert(climb->modifiers.permanentTotal == 8);
        assert(view.movement.grants.size() == 2);
        sheet.setRace("gargoyle");
        view = sheet.toView();
        assert(view.specialDefenses.damageReductions.front().baseValue == 10);
        const auto flight = std::ranges::find(view.movement.grants, MovementType::Fly, &MovementGrantView::type);
        assert(flight->baseUnits == 10 && flight->maneuverability == Maneuverability::Average);
        sheet.setRace("ghoran");
        view = sheet.toView();
        const auto arcana = std::ranges::find(view.skills.skills, SkillType::KnowledgeArcana, &SkillView::type);
        assert(arcana->classSkill);
        assert(view.specialDefenses.immunities.empty()); // Not the usual plant immunities.
        sheet.setRace("android");
        view = sheet.toView();
        assert(view.specialDefenses.immunities.size() == 2);
        const auto senseMotive = std::ranges::find(view.skills.skills, SkillType::SenseMotive, &SkillView::type);
        assert(senseMotive->modifiers.permanentTotal == -4);
        sheet.setRace("yaddithian");
        view = sheet.toView();
        assert(view.specialDefenses.energyResistances.front().energy == DamageType::Cold);
        assert(view.specialDefenses.energyResistances.front().effectiveValue == 5);
        sheet.clearRace();
        view = sheet.toView();
        assert(view.specialDefenses.energyResistances.empty());
        assert(view.specialDefenses.spellResistances.empty());
        assert(view.specialDefenses.damageReductions.empty());
    }

    void checkCoreRaceExamples()
    {
        CharacterSheet sheet;
        sheet.setRace("elf");
        sheet.selectAlternateRacialFeature("elf.woodcraft");
        auto view = sheet.toView();
        for (auto type : {SkillType::KnowledgeNature, SkillType::Survival})
        {
            const auto skill = std::ranges::find(view.skills.skills, type, &SkillView::type);
            assert(skill->modifiers.permanentTotal == 1);
            assert(skill->modifiers.conditionalTotals.size() == 1);
            assert(skill->modifiers.permanentTotal + skill->modifiers.conditionalTotals.front().value == 2);
        }
        sheet.setRace("drowNoble");
        view = sheet.toView();
        for (const auto &options : view.languages.options)
        {
            const bool signLanguage = std::ranges::find(options.languageIds, "drowSignLanguage") != options.languageIds.end();
            assert(signLanguage == (options.origin == LanguageOrigin::Intelligence));
        }
        sheet.setRace("halfling");
        for (const auto &[trait, type] : {
            std::pair{"halfling.watchful", SkillType::SenseMotive},
            std::pair{"halfling.greed", SkillType::Appraise}})
        {
            sheet.selectAlternateRacialFeature(trait);
            view = sheet.toView();
            const auto skill = std::ranges::find(view.skills.skills, type, &SkillView::type);
            assert(skill->modifiers.permanentTotal == 2);
            assert(skill->modifiers.conditionalTotals.size() == 1);
            assert(skill->modifiers.permanentTotal + skill->modifiers.conditionalTotals.front().value == 4);
            sheet.removeAlternateRacialFeature(trait);
        }
        sheet.setRace("human");
        for (const auto &options : sheet.toView().languages.options)
        {
            for (const auto *id : {"reptoid", "rougarou", "yaddithian"})
                assert(std::ranges::find(options.languageIds, id) != options.languageIds.end());
            assert(std::ranges::find(options.languageIds, "darkFolk") == options.languageIds.end());
            assert(std::ranges::find(options.languageIds, "drowSignLanguage") == options.languageIds.end());
        }
    }

    void checkFavored(const RaceDefinition &race, const CharacterSheetSaveData &baseline, const std::filesystem::path &path)
    {
        for (const auto *elements : {&race.qualities, &race.standardFeatures})
            for (const auto &element : *elements)
                for (const auto &effect : element.effects)
                {
                    const auto *bonus = std::get_if<FavoredClassBonusEffectDefinition>(&effect);
                    if (!bonus) continue;
                    assert(!bonus->classes.empty());
                    for (auto type : bonus->classes)
                    {
                        std::cerr << "  favored: " << bonus->id << '\n';
                        auto definition = test::classDefinition(type);
                        while (definition.progression.size() < static_cast<std::size_t>(bonus->selectionsPerBenefit))
                        {
                            auto next = definition.progression.back();
                            ++next.level;
                            definition.progression.push_back(next);
                        }
                        // Caster-level bonuses require the casting resource granted by the actual class.
                        ClassDefinitionManager fixture({definition});
                        const bool needsCasting = type == CharacterClassType::Sorcerer || type == CharacterClassType::Wizard;
                        auto &manager = needsCasting ? ClassDefinitionManager::instance() : fixture;
                        CharacterSheet firstLevel(baseline, manager);
                        firstLevel.setFavoredClass(type);
                        test::advanceSheetFixture(firstLevel, type);
                        auto data = firstLevel.toSaveData();
                        data.classes.classes.front().level = bonus->selectionsPerBenefit;
                        CharacterSheet sheet(data, manager);
                        auto view = sheet.toView().classes.favoredClasses.classes.front();
                        const auto found = std::ranges::find_if(view.options, [&](const auto &option) {
                            return option.id.ends_with(std::to_string(bonus->id.size()) + ":" + bonus->id);
                        });
                        if (!bonus->effectiveLevelChoice.empty())
                        {
                            // No class choice has been learned. Aasimar trait tests cover learned revelations.
                            assert(found == view.options.end());
                            continue;
                        }
                        assert(found != view.options.end() && found->available);
                        const auto id = found->id;
                        for (int level = 1; level <= bonus->selectionsPerBenefit; ++level)
                        {
                            sheet.selectFavoredClassBonus(type, level, id);
                            view = sheet.toView().classes.favoredClasses.classes.front();
                            const auto current = std::ranges::find(view.options, id, &FavoredClassBonusOptionView::id);
                            assert(current->benefits == level / bonus->selectionsPerBenefit);
                        }
                        if (race.id == "aphorite" && type == CharacterClassType::Wizard)
                        {
                            const auto casting = sheet.toView().spellcastings.castings.at(0);
                            assert(casting.baseCasterLevel == 3);
                            const auto &quotas = casting.repertoireDetails.quotas;
                            const auto quota = std::ranges::find_if(quotas, [](const auto &entry) {
                                return entry.remainingByLevel.contains(1) && entry.remainingByLevel.at(1) >= 2;
                            });
                            assert(quota != quotas.end());
                            const auto &groups = std::get<PreparedSpellcastingView>(casting.state).groups;
                            std::vector<SpellSlotId> slots;
                            std::optional<SpellSlotId> symbolSlot;
                            for (const auto &group : groups)
                                for (const auto &slot : group.slots)
                                {
                                    if (slot.slot.spellLevel == 1) slots.push_back(slot.slot);
                                    if (slot.slot.spellLevel == 2) symbolSlot = slot.slot;
                                }
                            assert(symbolSlot);
                            sheet.addSpellToRepertoire(casting.id, "symbolOfMirroring");
                            sheet.prepareSpell(casting.id, {*symbolSlot}, {"symbolOfMirroring"});
                            assert(sheet.previewSpellConsumption(casting.id, *symbolSlot, PreparedSpellConsumptionDefinition{}).casterLevel == 4);
                            assert(slots.size() >= 2);
                            for (const auto &[index, spell] : {std::pair{0, "protectionFromChaos"}, std::pair{1, "mageArmor"}})
                            {
                                sheet.selectRepertoireSpell(casting.id, {quota->grant.id, 1, spell});
                                sheet.prepareSpell(casting.id, {slots.at(index)}, {spell});
                                assert(sheet.previewSpellConsumption(casting.id, slots.at(index), PreparedSpellConsumptionDefinition{}).casterLevel == (index == 0 ? 4 : 3));
                            }
                        }
                        sheet.save(path);
                        auto restored = CharacterSheet::load(path, manager);
                        assert(persistence::toJson(restored.toSaveData()) == persistence::toJson(sheet.toSaveData()));
                        restored.clearRace();
                        assert(!restored.toView().classes.favoredClasses.classes.front().selections.front().active);
                    }
                }
    }
}

int main(int argc, char **argv)
{
    using namespace golarion;
    if (argc == 2 && std::string_view(argv[1]) == "--examples")
    {
        test::loadRaceFixtures();
        checkOtherRaceExamples();
        checkCoreRaceExamples();
        return 0;
    }
    checkAdaro();
    checkAndroid();
    checkAphorite();
    const auto catalog = catalog::loadRaceDefinitionCatalog();
    const auto path = std::filesystem::temp_directory_path() / "golarion-race-catalog-test.json";
    std::set<std::string> ids;
    for (const auto &entry : catalog)
    {
        const auto id = entry.at("id").get<std::string>();
        std::cerr << "race: " << id << '\n';
        assert(ids.insert(id).second);
        checkReminders(entry);
        const auto &race = RaceDefinitionManager::instance().get(id);
        CharacterSheet sheet;
        sheet.setRace(id);
        for (const auto *elements : {&race.qualities, &race.standardFeatures})
            for (const auto &element : *elements) exerciseChoices(sheet, element);
        const auto baseline = sheet.toSaveData();
        sheet.save(path);
        auto restored = CharacterSheet::load(path);
        assert(persistence::toJson(restored.toSaveData()) == persistence::toJson(baseline));
        for (const auto &alternate : race.alternateFeatures)
        {
            std::cerr << "  alternate: " << alternate.id << '\n';
            sheet.selectAlternateRacialFeature(alternate.id);
            exerciseChoices(sheet, alternate);
            auto view = sheet.toView().race;
            for (const auto &replaced : alternate.replaces)
                assert(std::ranges::find(view.activeElements, replaced, &RacialElementView::id) == view.activeElements.end());
            sheet.save(path);
            auto alternateRestored = CharacterSheet::load(path);
            assert(persistence::toJson(alternateRestored.toSaveData()) == persistence::toJson(sheet.toSaveData()));
            sheet.removeAlternateRacialFeature(alternate.id);
        }
        sheet.clearRace();
        assert(sheet.toView().race.activeElements.empty());
        assert(sheet.toView().languages.spoken.empty());
        assert(sheet.toView().specialDefenses.immunities.empty());
        checkFavored(race, baseline, path);
    }
    assert(ids.size() == RaceDefinitionManager::instance().listRaces().size());
    std::filesystem::remove(path);
}
