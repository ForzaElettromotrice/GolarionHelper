#include "../fixtures/advance_sheet.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/persistence/json.hpp"
#include <nlohmann/json.hpp>
#include <cassert>
#include <filesystem>

namespace
{
    using namespace golarion;
    template<class F> void rejects(F action)
    {
        bool rejected = false;
        try { action(); } catch (const std::exception &) { rejected = true; }
        assert(rejected);
    }
    std::string key(const std::string &effect) { return "class.effect.6:wizard5:start" + std::to_string(effect.size()) + ":" + effect; }
}

int main()
{
    using namespace golarion;
    ClassDefinition definition{.type = CharacterClassType::Wizard, .name = "Test", .description = "Test", .hitDie = ClassHitDie::D6,
        .skillRanksPerLevel = 2, .progression = {{1, 0, {{SavingThrowType::Fortitude, 0}, {SavingThrowType::Reflex, 0}, {SavingThrowType::Will, 2}}}}, .features = {{"casting", "Incantesimi", "Test", {{.id = "start", .level = 1}}}}};
    auto &effects = definition.features[0].progression[0].effects;
    for (const auto &[id, mode] : {std::pair{"p", SpellcastingMode::Prepared}, {"s", SpellcastingMode::Spontaneous}, {"f", SpellcastingMode::Flexible}})
    {
        effects.push_back(SpellcastingGrantEffectDefinition{id, mode, CharacterClassType::Wizard});
        effects.push_back(SpellRepertoireQuotaEffectDefinition{std::string(id) + "known", key(id), {{3, 1}}});
        effects.push_back(SpellSlotGrantEffectDefinition{std::string(id) + "slots", key(id), SpellSlotPoolType::Casting, {{3, 2}, {4, 2}}});
    }
    effects.push_back(SpellSlotGrantEffectDefinition{"preparations", key("f"), SpellSlotPoolType::Preparation, {{3, 1}, {4, 1}}});
    auto silent = nlohmann::json{{"id", "silent"}, {"type", "metamagicGrant"}, {"castingId", key("p")}, {"phase", "preparation"}, {"metamagic", "silent"}};
    effects.push_back(effectDefinitionFromJson(silent));
    ClassDefinitionManager catalog({definition});
    CharacterSheet sheet(catalog);
    test::advanceSheetFixture(sheet, CharacterClassType::Wizard, 6);
    sheet.addContainer({.id = "home", .name = "Casa", .allowsPossessionEffects = false});
    sheet.addItem({.id = "cloak", .itemDefinitionId = "cloakOfResistance1", .quantity = 1}, "home");
    sheet.moveItem("cloak");
    sheet.equipItem("cloak");
    assert(sheet.toView().inventory.items.front().equipped);
    rejects([&] { sheet.removeItem("cloak"); });
    sheet.unequipItem("cloak", "home");
    assert(!sheet.toView().inventory.items.front().equipped);
    sheet.equipItem("cloak");

    for (const auto *id : {"p", "s", "f"}) sheet.selectRepertoireSpell(key(id), {key(std::string(id) + "known"), 3, "fireball"});
    const SpellSlotId p{key("pslots"), 4, 0}, s{key("sslots"), 3, 0}, f{key("fslots"), 3, 0}, preparation{key("preparations"), 3, 0};
    rejects([&] { sheet.prepareSpell(key("s"), {s}, {"fireball"}); });
    rejects([&] { sheet.addSpellToRepertoire("missing", "fireball"); });
    const SpellPreparationDefinition preparationDefinition{.spellId = "fireball", .metamagic = {{MetamagicType::Silent, key("silent"), {}}}};
    sheet.prepareSpell(key("p"), {p}, preparationDefinition);
    assert(preparationDefinition.spellId == "fireball" && preparationDefinition.metamagic.size() == 1);
    sheet.prepareFlexibleSpell(key("f"), preparation, {"fireball"});
    auto result = sheet.consumePreparedSpell(key("p"), p);
    assert(result.metamagic->requiredSlotLevel == 4);
    sheet.consumeSpontaneousSpell(key("s"), s, {"fireball"});
    sheet.consumeFlexibleSpell(key("f"), f, {preparation});
    rejects([&] { sheet.consumeSpontaneousSpell(key("s"), s, {"fireball"}); });
    rejects([&] { sheet.consumePreparedSpell(key("f"), f); });
    const auto before = persistence::toJson(sheet.toSaveData());
    const auto path = std::filesystem::temp_directory_path() / "golarion-sheet-operations-test.json";
    sheet.save(path);
    auto restored = CharacterSheet::load(path, catalog);
    std::filesystem::remove(path);
    assert(persistence::toJson(restored.toSaveData()) == before);
    assert(restored.toView().inventory.items.front().equipped);
    for (const auto &entry : restored.toView().spellcastings.castings) assert(entry.repertoire == std::vector<std::string>{"fireball"});
    rejects([&] { restored.consumeFlexibleSpell(key("f"), f, {preparation}); });
    restored.clearSpellSlot(key("p"), p);
    restored.clearSpellSlot(key("s"), s);
    restored.clearSpellSlot(key("f"), f);
    restored.consumeSpontaneousSpell(key("s"), s, {"fireball"});
    restored.consumeFlexibleSpell(key("f"), f, {preparation});
    restored.clearFlexiblePreparation(key("f"), preparation);
    restored.unequipItem("cloak");
    restored.removeItem("cloak");
    assert(restored.toView().inventory.items.empty());
    CharacterSheet sorcerer;
    test::advanceSheetFixture(sorcerer, CharacterClassType::Sorcerer);
    const ClassOptionDefinition draconic{"sorcerer.bloodlineSelection.level1", "bloodline", "option.52738a346e80"};
    const auto perception = [&] {
        const auto skills = sorcerer.toView().skills.skills;
        return *std::ranges::find(skills, SkillType::Perception, &SkillView::type);
    };
    assert(!perception().classSkill);
    sorcerer.selectClassOption(CharacterClassType::Sorcerer, draconic);
    assert(perception().classSkill && perception().ranks == 0 && perception().classSkillBonus == 0);
    {
        CharacterSheet reptoid(sorcerer.toSaveData(), ClassDefinitionManager::instance());
        reptoid.setRace("reptoid");
        reptoid.createAttack({"full", "Naturali", "base.fullAttack"});
        const auto groups = reptoid.toView().enhancements.groups;
        const auto claws = std::ranges::find(groups, "Artigli draconici", &EnhancementGroupView::name);
        assert(claws == groups.end());
        const auto checkRoutine = [](CharacterSheet &sheet, bool active) {
            const auto attacks = sheet.toView().attacks.attacks.at(0).calculatedAttacks;
            assert(attacks.size() == 3);
            assert(std::ranges::count(attacks, "Morso", &CalculatedAttackView::strikeName) == 1);
            assert(std::ranges::count_if(attacks, [](const auto &attack) { return attack.strikeName.starts_with("Artiglio draconico"); })
                == (active ? 2 : 0));
        };
        checkRoutine(reptoid, true);
        CharacterSheet loaded(persistence::fromJson(persistence::toJson(reptoid.toSaveData())), ClassDefinitionManager::instance());
        checkRoutine(loaded, true);
        auto oldSave = nlohmann::json::parse(persistence::toJson(reptoid.toSaveData()));
        const std::string oldGroup = "class.effect.8:sorcerer84:sorcerer.bloodlineSelection.level1.choice.bloodline.option.option.52738a346e80.claws11:enhancement";
        oldSave["activeClassEnhancements"] = {oldGroup};
        oldSave["attacks"]["attacks"].push_back({{"id", "single"}, {"name", "Artiglio"}, {"routineId", "base.standardAttack"},
            {"assignments", {{{"slotId", "strike"}, {"strikeGrantId", enhancementEffectId(oldGroup, "leftClaw")}}}}});
        CharacterSheet migrated(persistence::fromJson(oldSave.dump()), ClassDefinitionManager::instance());
        const auto configured = migrated.toView().attacks.attacks;
        const auto single = std::ranges::find(configured, "single", &AttackView::id);
        assert(single != configured.end() && single->complete && single->calculatedAttacks.at(0).strikeName == "Artiglio draconico sinistro");
        loaded.unselectClassOption(CharacterClassType::Sorcerer, draconic);
        checkRoutine(loaded, false);
    }
    sorcerer.unselectClassOption(CharacterClassType::Sorcerer, draconic);
    assert(!perception().classSkill);
    const auto casting = sorcerer.toView().spellcastings.castings.at(0);
    assert(std::get<SpontaneousSpellcastingView>(casting.state).atWillCantrips);
    const auto quota = std::ranges::find_if(casting.repertoireDetails.quotas,
        [](const auto &entry) { return entry.remainingByLevel.contains(0); });
    assert(quota != casting.repertoireDetails.quotas.end());
    sorcerer.selectRepertoireSpell(casting.id, {quota->grant.id, 0, "rayOfFrost"});
    sorcerer.addItem({"armor", "leatherArmor"});
    sorcerer.equipItem("armor");
    assert(sorcerer.cantripFailurePercent(casting.id, {"rayOfFrost"}) == 10);
    const auto beforeCantrip = persistence::toJson(sorcerer.toSaveData());
    for (int i = 0; i < 2; ++i)
        assert(!sorcerer.castCantrip(casting.id, {"rayOfFrost"}).effects.empty());
    assert(persistence::toJson(sorcerer.toSaveData()) == beforeCantrip);
    CharacterSheet loadedSorcerer(persistence::fromJson(beforeCantrip), ClassDefinitionManager::instance());
    assert(loadedSorcerer.castCantrip(casting.id, {"rayOfFrost"}).metamagic->requiredSlotLevel == 0);

    for (const auto type : {CharacterClassType::Wizard, CharacterClassType::Cleric, CharacterClassType::Arcanist})
    {
        CharacterSheet caster;
        test::advanceSheetFixture(caster, type);
        const auto entry = caster.toView().spellcastings.castings.at(0);
        if (std::ranges::find(entry.repertoire, "detectMagic") == entry.repertoire.end())
            caster.addSpellToRepertoire(entry.id, "detectMagic");

        const auto findPreparation = [](const auto &groups) {
            const auto group = std::ranges::find_if(groups, [](const auto &candidate) {
                return !candidate.grant.allowedSpellIds && candidate.grant.dailyCapacityByLevel.contains(0);
            });
            assert(group != groups.end());
            return SpellSlotId{group->grant.id, 0, 0};
        };
        if (type == CharacterClassType::Arcanist)
        {
            const auto &state = std::get<FlexibleSpellcastingView>(entry.state);
            assert(state.atWillCantrips);
            const auto slot = findPreparation(state.preparationGroups);
            rejects([&] { caster.castFlexibleCantrip(entry.id, {slot}); });
            caster.prepareFlexibleSpell(entry.id, slot, {"detectMagic"});
            const auto prepared = persistence::toJson(caster.toSaveData());
            assert(caster.flexibleCantripFailurePercent(entry.id, {slot}) == 0);
            for (int i = 0; i < 2; ++i)
                assert(caster.castFlexibleCantrip(entry.id, {slot}).metamagic->requiredSlotLevel == 0);
            assert(persistence::toJson(caster.toSaveData()) == prepared);
            caster.clearFlexiblePreparation(entry.id, slot);
            rejects([&] { caster.castFlexibleCantrip(entry.id, {slot}); });
        }
        else
        {
            const auto &state = std::get<PreparedSpellcastingView>(entry.state);
            assert(state.atWillCantrips);
            const auto slot = findPreparation(state.groups);
            caster.prepareSpell(entry.id, {slot}, {"detectMagic"});
            const auto prepared = persistence::toJson(caster.toSaveData());
            assert(caster.validateSpellConsumption(entry.id, slot, PreparedSpellConsumptionDefinition{}) == 0);
            for (int i = 0; i < 2; ++i)
                assert(caster.consumePreparedSpell(entry.id, slot).metamagic->requiredSlotLevel == 0);
            assert(persistence::toJson(caster.toSaveData()) == prepared);
            caster.clearSpellSlot(entry.id, slot);
            rejects([&] { caster.consumePreparedSpell(entry.id, slot); });
        }
    }

}
