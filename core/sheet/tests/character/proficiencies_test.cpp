#include "../fixtures/advance_sheet.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/equipment/item_definition_json.hpp"
#include "golarion/persistence/json.hpp"

#include <algorithm>
#include <cassert>
#include <tuple>
#include <nlohmann/json.hpp>

namespace
{
    using namespace golarion;
    const StrikeView &strike(const CharacterSheetView &view, std::string_view name)
    {
        const auto found = std::ranges::find(view.strikes.strikes, name, &StrikeView::name);
        assert(found != view.strikes.strikes.end());
        return *found;
    }
}

int main()
{
    using namespace golarion;
    using Json = nlohmann::json;

    const Json single{{"id", "training"}, {"type", "proficiencyGrant"}, {"weaponId", "longsword"}};
    const auto grant = effectDefinitionFromJson(single);
    assert(effectDefinitionToJson(grant) == single);
    for (const Json &invalid : {Json{{"weaponCategory", "bad"}}, Json{{"weaponId", "dagger"}, {"weaponCategory", "simple"}}, Json::object()})
    {
        Json input{{"type", "proficiencyGrant"}, {"id", "invalid"}};
        input.update(invalid);
        bool rejected = false;
        try { effectDefinitionFromJson(input); }
        catch (const std::invalid_argument &) { rejected = true; }
        assert(rejected);
    }

    CharacterSheet sheet;
    sheet.addItem({"blade", "longsword"});
    sheet.addItem({"knife", "dagger"});
    assert(strike(sheet.toView(), "Pugnale").proficiencyPenalty == -4);
    test::advanceSheetFixture(sheet, CharacterClassType::Sorcerer);
    sheet.addItem({"leather", "leatherArmor"});
    sheet.addItem({"woodenShield", "lightWoodenShield"});
    sheet.equipItem("leather");
    sheet.equipItem("woodenShield");
    assert(sheet.toView().spellcastings.castings.front().somaticFailurePercent == 15);
    sheet.unequipItem("woodenShield");
    sheet.unequipItem("leather");
    sheet.removeItem("woodenShield");
    sheet.removeItem("leather");

    CharacterSheet bard;
    test::advanceSheetFixture(bard, CharacterClassType::Bard);
    bard.addItem({"leather", "leatherArmor"});
    bard.addItem({"shield", "lightWoodenShield"});
    bard.equipItem("leather");
    bard.equipItem("shield");
    const auto bardView = bard.toView();
    assert(bardView.spellcastings.castings.front().somaticFailurePercent == 0);
    assert(bardView.skills.armorCheckPenalty.nonproficiencyPenalty == 0);
    auto view = sheet.toView();
    assert(view.strikes.proficiencies.size() == 1);
    assert(strike(view, "Pugnale").proficiencyPenalty == 0);
    assert(strike(view, "Pugnale (lancio)").proficiencyPenalty == 0);
    const auto &sword = strike(view, "Spada lunga");
    assert(sword.proficiencyPenalty == -4);
    auto before = sword.attackAbilityOptions.front();
    sheet.createAttack({"swing", "Attacco", std::string(StandardAttackRoutineId)});
    sheet.assignStrikeToAttack("swing", StandardAttackSlotId, sword.grantId);
    sheet.createAttack({"pair", "Due armi", std::string(TwoWeaponFightingRoutineId)});
    sheet.assignStrikeToAttack("pair", TwoWeaponFightingMainHandSlotId, strike(view, "Pugnale").grantId);
    bool sameItemRejected = false;
    try { sheet.assignStrikeToAttack("pair", TwoWeaponFightingOffHandSlotId, strike(view, "Pugnale (lancio)").grantId); }
    catch (const std::invalid_argument &) { sameItemRejected = true; }
    assert(sameItemRejected);
    sheet.assignStrikeToAttack("pair", TwoWeaponFightingMainHandSlotId, sword.grantId);
    sheet.assignStrikeToAttack("pair", TwoWeaponFightingOffHandSlotId, strike(view, "Pugnale").grantId);
    const auto paired = sheet.toView().attacks.attacks.back();
    assert(paired.usable && paired.calculatedAttacks.size() == 2);
    for (const auto &hit : paired.calculatedAttacks)
    {
        const auto &base = strike(view, hit.strikeName);
        assert(hit.strike.proficiencyPenalty == base.proficiencyPenalty);
        assert(hit.strike.attackAbilityOptions.front().attackBonus == base.attackAbilityOptions.front().attackBonus + hit.totalAttackBonusAdjustment);
    }
    sheet.addEnhancementGroup({"lesson", "Addestramento", {grant}});
    auto trained = sheet.toView();
    const auto &hit = trained.attacks.attacks.front().calculatedAttacks.front().strike;
    assert(hit.proficiencyPenalty == 0);
    assert(hit.attackAbilityOptions.front().attackBonus == before.attackBonus + 4);
    assert(hit.attackAbilityOptions.front().criticalConfirmationBonus == before.criticalConfirmationBonus + 4);
    assert(hit.damageAbilityOptions.front().abilityContribution == sword.damageAbilityOptions.front().abilityContribution);
    sheet.addEnhancementGroup({"anotherLesson", "Seconda fonte", {grant}});
    sheet.removeEnhancementGroup("lesson");

    CharacterSheet restored(persistence::fromJson(persistence::toJson(sheet.toSaveData())), ClassDefinitionManager::instance());
    assert(strike(restored.toView(), "Spada lunga").proficiencyPenalty == 0);
    restored.setEnhancementGroupActive("anotherLesson", false);
    auto untrained = restored.toView();
    const auto &attack = untrained.attacks.attacks.front();
    assert(attack.usable && attack.calculatedAttacks.front().strike.attackAbilityOptions.front().attackBonus == before.attackBonus);
    assert(strike(untrained, "Pugnale").proficiencyPenalty == 0);
    restored.removeClassLevel(CharacterClassType::Sorcerer);
    assert(strike(restored.toView(), "Pugnale").proficiencyPenalty == -4);

    for (const auto &[id, slot, category, magnitude] : {
        std::tuple{"mail", "armor", "light", "2"}, std::tuple{"buckler", "shield", "shield", "1"}})
    {
        Json effect{{"id", "penalty"}, {"type", "armorCheckPenalty"}, {"expression", magnitude},
                    {"armorCategory", category}, {"activation", "equipped"}};
        restored.addCustomItemDefinition(itemDefinitionFromJson({
            {"id", id}, {"name", id}, {"slot", slot}, {"tags", Json::array()}, {"weightGrams", 0},
            {"volumeMilliliters", 0}, {"effects", Json::array({effect})}}));
        restored.addItem({id, id});
    }
    restored.addEnhancementGroup({"physicalCheck", "Prova di Forza", {effectDefinitionFromJson({
        {"type", "skillAbilityReplacement"}, {"id", "replacement"}, {"resource", "skill.intimidate"}, {"ability", "str"}})}});
    const auto baseline = restored.toView();
    const auto checkEquipment = [&](const CharacterSheetView &current, int ordinary, int untrained)
    {
        const auto &penalty = current.skills.armorCheckPenalty;
        assert(penalty.total == ordinary && penalty.nonproficiencyPenalty == untrained);
        auto acrobatics = std::ranges::find(current.skills.skills, SkillType::Acrobatics, &SkillView::type);
        assert(acrobatics->appliedArmorCheckPenalty == ordinary);
        const auto intimidate = [](const CharacterSheetView &view) -> const SkillView & {
            return *std::ranges::find(view.skills.skills, SkillType::Intimidate, &SkillView::type);
        };
        assert(intimidate(current).abilityOptions.front().totalValue == intimidate(baseline).abilityOptions.front().totalValue);
        assert(intimidate(current).abilityOptions.back().totalValue == intimidate(baseline).abilityOptions.back().totalValue - untrained);
        const auto &original = strike(baseline, "Spada lunga").attackAbilityOptions.front();
        const auto &equipped = strike(current, "Spada lunga").attackAbilityOptions.front();
        assert(equipped.attackBonus == original.attackBonus - untrained);
        assert(equipped.criticalConfirmationBonus == original.criticalConfirmationBonus - untrained);
        assert(current.initiative.abilityOptions.front().totalValue == baseline.initiative.abilityOptions.front().totalValue - untrained);
    };
    checkEquipment(baseline, 0, 0);
    restored.equipItem("mail");
    restored.equipItem("buckler");
    checkEquipment(restored.toView(), 3, 3);
    restored.addEnhancementGroup({"load", "Carico", {effectDefinitionFromJson({
        {"type", "armorCheckPenalty"}, {"id", "loadPenalty"}, {"expression", "5"}})}});
    checkEquipment(restored.toView(), 5, 3);
    restored.removeEnhancementGroup("load");
    restored.addExtraFeatSlot("armorTraining");
    restored.selectFeat("armorTraining", "armorProficiencyLight");
    checkEquipment(restored.toView(), 3, 1);
    restored.addExtraFeatSlot("towerTraining");
    restored.selectFeat("towerTraining", "towerShieldProficiency");
    checkEquipment(restored.toView(), 3, 1);
    restored.addExtraFeatSlot("shieldTraining");
    restored.selectFeat("shieldTraining", "shieldProficiency");
    checkEquipment(restored.toView(), 3, 0);
    CharacterSheet equippedSheet(persistence::fromJson(persistence::toJson(restored.toSaveData())), ClassDefinitionManager::instance());
    checkEquipment(equippedSheet.toView(), 3, 0);
    equippedSheet.removeFeat("armorTraining");
    checkEquipment(equippedSheet.toView(), 3, 2);
    equippedSheet.unequipItem("mail");
    checkEquipment(equippedSheet.toView(), 1, 0);

    sheet.addExtraFeatSlot("classTraining");
    sheet.selectFeat("classTraining", "armorProficiencyLight");
    sheet.selectFeat("base.feat.level1", "armorProficiencyMedium");
    assert(sheet.toView().inventory.armorProficiencies.size() == 2);
    sheet.removeFeat("classTraining");
    assert(sheet.toView().inventory.armorProficiencies.empty());
}
