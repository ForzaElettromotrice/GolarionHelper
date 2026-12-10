#include "../fixtures/advance_sheet.hpp"

#include <algorithm>
#include <cassert>

using namespace golarion;

namespace
{
    SkillView skill(CharacterSheet &sheet, SkillType type)
    {
        const auto skills = sheet.toView().skills.skills;
        const auto found = std::ranges::find(skills, type, &SkillView::type);
        assert(found != skills.end());
        return *found;
    }
    void checkSorcererGoodSpells()
    {
        constexpr auto type = CharacterClassType::Sorcerer;
        CharacterSheet baseline;
        baseline.setRace("aasimar");
        baseline.setAbilityBaseValue(AbilityType::Charisma, 16);
        test::advanceSheetFixture(baseline, type);
        auto data = baseline.toSaveData();
        data.classes.classes.front().level = 8;
        data.classes.favoredClasses.selectedClasses.insert(type);
        CharacterSheet sorcerer(data, ClassDefinitionManager::instance());
        const auto view = sorcerer.toView();
        const auto &casting = view.spellcastings.castings.front();
        const auto &quotas = casting.repertoireDetails.quotas;
        const auto quota = std::ranges::find_if(quotas, [](const auto &entry) {
            return entry.remainingByLevel.contains(1) && entry.remainingByLevel.at(1) >= 2;
        });
        assert(quota != quotas.end());
        const SpontaneousSpellConsumptionDefinition good{"protectionFromEvil"}, ordinary{"mageArmor"};
        sorcerer.selectRepertoireSpell(casting.id, {quota->grant.id, 1, good.spellId});
        sorcerer.selectRepertoireSpell(casting.id, {quota->grant.id, 1, ordinary.spellId});
        const auto &groups = std::get<SpontaneousSpellcastingView>(casting.state).groups;
        std::optional<SpellSlotId> slot;
        for (const auto &group : groups)
            for (const auto &entry : group.slots)
                if (entry.slot.spellLevel == 1) slot = entry.slot;
        assert(slot);
        const auto &options = view.classes.favoredClasses.classes.front().options;
        const auto option = std::ranges::find_if(options, [](const auto &entry) { return entry.name.starts_with("Stregone"); });
        assert(option != options.end());
        for (int level = 1; level <= 8; ++level)
        {
            sorcerer.selectFavoredClassBonus(type, level, option->id);
            assert(sorcerer.previewSpellConsumption(casting.id, *slot, good).casterLevel == 8 + level / 4);
            assert(sorcerer.previewSpellConsumption(casting.id, *slot, ordinary).casterLevel == 8);
        }
        CharacterSheet restored(sorcerer.toSaveData(), ClassDefinitionManager::instance());
        restored.clearFavoredClassBonus(type, 1);
        assert(restored.previewSpellConsumption(casting.id, *slot, good).casterLevel == 9);
        assert(restored.consumeSpontaneousSpell(casting.id, *slot, good).metamagic->casterLevel == 9);
    }

    void checkOracleRevelations()
    {
        constexpr auto type = CharacterClassType::Oracle;
        CharacterSheet baseline;
        baseline.setRace("aasimar");
        test::advanceSheetFixture(baseline, type);
        auto data = baseline.toSaveData();
        data.classes.classes.front().level = 12;
        data.classes.favoredClasses.selectedClasses.insert(type);
        CharacterSheet oracle(data, ClassDefinitionManager::instance());
        const auto revelation = [](CharacterSheet &sheet)
        {
            const auto view = sheet.toView();
            const auto &features = view.classes.classes.front().features;
            const auto found = std::ranges::find(features, "Rivelazione", &ClassFeatureView::name);
            assert(found != features.end());
            return *found;
        };
        const auto bonuses = [](CharacterSheet &sheet)
        {
            auto options = sheet.toView().classes.favoredClasses.classes.front().options;
            std::erase_if(options, [](const auto &option) { return option.choiceGroup != "Oracolo — Rivelazione"; });
            return options;
        };
        assert(bonuses(oracle).empty());
        auto feature = revelation(oracle);
        std::vector<ClassOptionDefinition> learned;
        std::vector<std::string> names;
        for (const auto &stage : feature.acquisitions)
        {
            if (!stage.active || stage.choices.empty() || learned.size() == 2) continue;
            const auto &choice = stage.choices.front();
            const auto &option = choice.options.at(learned.size());
            learned.push_back({stage.id, choice.id, option.id});
            names.push_back(option.name);
            oracle.selectClassOption(type, learned.back());
        }
        assert(learned.size() == 2);
        const auto options = bonuses(oracle);
        assert(options.size() == 2);
        std::vector<std::string> ids;
        for (const auto &name : names)
        {
            const auto match = std::ranges::find(options, name, &FavoredClassBonusOptionView::name);
            assert(match != options.end() && match->available);
            ids.push_back(match->id);
        }
        const auto check = [&](CharacterSheet &sheet, int first, int second)
        {
            const auto params = revelation(sheet).parameters;
            assert(params.size() == 2);
            for (std::size_t n = 0; n < names.size(); ++n)
            {
                const auto param = std::ranges::find(params, names[n] + " · Livello effettivo", &ClassFeatureParameterView::name);
                assert(param != params.end() && param->value == (n == 0 ? first : second));
            }
        };
        for (int level = 1; level <= 5; ++level) oracle.selectFavoredClassBonus(type, level, ids[0]);
        oracle.selectFavoredClassBonus(type, 6, ids[1]);
        check(oracle, 12, 12);
        oracle.selectFavoredClassBonus(type, 6, ids[0]);
        check(oracle, 13, 12);
        for (int level = 7; level <= 12; ++level) oracle.selectFavoredClassBonus(type, level, ids[0]);
        check(oracle, 14, 12);
        CharacterSheet restored(oracle.toSaveData(), ClassDefinitionManager::instance());
        check(restored, 14, 12);
        restored.unselectClassOption(type, learned[0]);
        assert(bonuses(restored).size() == 1 && revelation(restored).parameters.size() == 1);
        CharacterSheet suspended(restored.toSaveData(), ClassDefinitionManager::instance());
        const auto inactive = suspended.toView().classes.favoredClasses.classes.front().selections;
        assert(inactive.size() == 12 && std::ranges::none_of(inactive, &FavoredClassBonusSelectionView::active));
        const auto later = std::ranges::find_if(feature.acquisitions, [](const auto &stage) {
            return stage.level == 7 && !stage.choices.empty();
        });
        assert(later != feature.acquisitions.end());
        suspended.selectClassOption(type, {later->id, learned[0].choiceId, learned[0].optionId});
        check(suspended, 14, 12);
        suspended.clearFavoredClassBonus(type, 1);
        check(suspended, 13, 12);
        suspended.clearRace();
        assert(bonuses(suspended).empty());
        check(suspended, 12, 12);
    }

    void checkPaladinAuras()
    {
        constexpr auto type = CharacterClassType::Paladin;
        CharacterSheet paladin;
        paladin.setRace("aasimar");
        paladin.setAlignment(Alignment::LawfulGood);
        paladin.setFavoredClass(type);
        while (paladin.level() < 7) test::advanceSheetFixture(paladin, type, 6);
        const auto options = paladin.toView().classes.favoredClasses.classes.front().options;
        const auto option = std::ranges::find_if(options, [](const auto &entry) { return entry.name.starts_with("Paladino"); });
        assert(option != options.end());
        const auto check = [](CharacterSheet &sheet, int expected)
        {
            const auto view = sheet.toView();
            const auto &entry = view.classes.classes.front();
            for (const auto &[name, level] : {std::pair{"Aura di Coraggio", 3}, {"Aura di Fermezza", 8}, {"Aura di Rettitudine", 17}})
            {
                const auto aura = std::ranges::find(entry.features, name, &ClassFeatureView::name);
                assert(aura != entry.features.end());
                if (entry.level < level) assert(aura->parameters.empty());
                else assert(aura->parameters.size() == 1 && aura->parameters.front().value == expected);
            }
        };
        for (int level = 1; level <= 5; ++level) paladin.selectFavoredClassBonus(type, level, option->id);
        check(paladin, 4);
        paladin.selectFavoredClassBonus(type, 6, option->id);
        check(paladin, 5);
        test::advanceSheetFixture(paladin, type, 6);
        check(paladin, 5);
        while (paladin.level() < 17) test::advanceSheetFixture(paladin, type, 6);
        CharacterSheet restored(paladin.toSaveData(), ClassDefinitionManager::instance());
        check(restored, 5);
        for (int level = 7; level <= 12; ++level) restored.selectFavoredClassBonus(type, level, option->id);
        check(restored, 6);
        restored.clearFavoredClassBonus(type, 1);
        check(restored, 5);
    }

    void checkClericChannel()
    {
        CharacterSheet baseline;
        baseline.setRace("aasimar");
        test::advanceSheetFixture(baseline, CharacterClassType::Cleric);
        auto data = baseline.toSaveData();
        data.classes.classes.front().level = 4;
        data.classes.favoredClasses.selectedClasses.insert(CharacterClassType::Cleric);
        CharacterSheet cleric(data, ClassDefinitionManager::instance());
        const auto options = cleric.toView().classes.favoredClasses.classes.front().options;
        const auto option = std::ranges::find_if(options, [](const auto &entry) { return entry.name.starts_with("Chierico"); });
        assert(option != options.end());
        const auto damageBonus = [](CharacterSheet &sheet)
        {
            const auto view = sheet.toView();
            const auto &features = view.classes.classes.front().features;
            const auto channel = std::ranges::find(features, "Incanalare Energia", &ClassFeatureView::name);
            assert(channel != features.end() && channel->parameters.size() == 1);
            const auto &bonus = channel->parameters.front();
            assert(bonus.id == "favoredChannelDamage");
            return bonus.value;
        };
        assert(damageBonus(cleric) == 0);
        for (int level = 1; level <= 4; ++level)
        {
            cleric.selectFavoredClassBonus(CharacterClassType::Cleric, level, option->id);
            assert(damageBonus(cleric) == level / 2);
        }
        CharacterSheet restored(cleric.toSaveData(), ClassDefinitionManager::instance());
        assert(damageBonus(restored) == 2);
        restored.clearFavoredClassBonus(CharacterClassType::Cleric, 2);
        assert(damageBonus(restored) == 1);
    }

    void checkCavalierChallenge()
    {
        CharacterSheet baseline;
        baseline.setRace("aasimar");
        baseline.addItem({"knife", "dagger"});
        test::advanceSheetFixture(baseline, CharacterClassType::Cavalier);
        auto data = baseline.toSaveData();
        data.classes.classes.front().level = 8;
        data.classes.favoredClasses.selectedClasses.insert(CharacterClassType::Cavalier);
        CharacterSheet cavalier(data, ClassDefinitionManager::instance());
        const auto options = cavalier.toView().classes.favoredClasses.classes.front().options;
        const auto option = std::ranges::find_if(options, [](const auto &entry) { return entry.name.find("Sfida") != std::string::npos; });
        assert(option != options.end());
        const auto check = [](CharacterSheet &sheet, int expected)
        {
            const auto view = sheet.toView();
            const auto &features = view.classes.classes.front().features;
            const auto challenge = std::ranges::find(features, "Sfida", &ClassFeatureView::name);
            assert(challenge != features.end() && challenge->parameters.at(0).value == expected);
            for (const auto &acquisition : challenge->acquisitions) assert(acquisition.active == (acquisition.level == 7));
            assert(!view.strikes.strikes.empty());
            for (const auto &strike : view.strikes.strikes)
            {
                const auto &bonuses = strike.damageModifiers.conditionalTotals;
                const auto damage = std::ranges::find_if(bonuses, [](const auto &bonus) { return bonus.condition == "Contro il bersaglio della propria Sfida"; });
                if (strike.mode == AttackMode::Melee) assert(damage != bonuses.end() && damage->value == expected);
                else assert(damage == bonuses.end());
            }
        };
        check(cavalier, 8);
        for (int level = 1; level <= 8; ++level)
        {
            cavalier.selectFavoredClassBonus(CharacterClassType::Cavalier, level, option->id);
            check(cavalier, 8 + level / 4);
        }
        CharacterSheet restored(cavalier.toSaveData(), ClassDefinitionManager::instance());
        check(restored, 10);
        restored.clearFavoredClassBonus(CharacterClassType::Cavalier, 4);
        check(restored, 9);
    }

    void checkBardPerformance()
    {
        CharacterSheet baseline;
        baseline.setRace("aasimar");
        test::advanceSheetFixture(baseline, CharacterClassType::Bard);
        auto data = baseline.toSaveData();
        data.classes.classes.front().level = 10;
        data.classes.favoredClasses.selectedClasses.insert(CharacterClassType::Bard);
        CharacterSheet bard(data, ClassDefinitionManager::instance());
        const auto initial = bard.toView();
        const auto &options = initial.classes.favoredClasses.classes.at(0).options;
        const auto option = std::ranges::find(options, "Ispirare Coraggio", &FavoredClassBonusOptionView::name);
        assert(option != options.end());
        assert(std::ranges::count(options, "Bardo — Esibizione bardica", &FavoredClassBonusOptionView::choiceGroup) == 13);
        const auto competence = std::ranges::find(options, "Ispirare Competenza", &FavoredClassBonusOptionView::name);
        assert(competence != options.end());
        const auto group = std::ranges::find(initial.enhancements.groups, "Ispirare Coraggio", &EnhancementGroupView::name);
        assert(group != initial.enhancements.groups.end() && !group->active);
        bard.setEnhancementGroupActive(group->id, true);
        const auto check = [](CharacterSheet &sheet, int expected)
        {
            const auto view = sheet.toView();
            const auto group = std::ranges::find(view.enhancements.groups, "Ispirare Coraggio", &EnhancementGroupView::name);
            assert(group != view.enhancements.groups.end() && group->active && group->enhancements.size() == 3);
            for (const auto &effect : group->enhancements) assert(effect.resolvedValue == expected);
            for (const auto &save : view.savingThrows.savingThrows)
                assert(std::ranges::any_of(save.modifiers.conditionalTotals, [expected](const auto &bonus) {
                    return bonus.condition == "Contro charme e paura" && bonus.value == expected;
                }));
        };
        for (int level = 1; level <= 5; ++level) bard.selectFavoredClassBonus(CharacterClassType::Bard, level, option->id);
        bard.selectFavoredClassBonus(CharacterClassType::Bard, 6, competence->id);
        check(bard, 2);
        bard.selectFavoredClassBonus(CharacterClassType::Bard, 6, option->id);
        check(bard, 3);
        assert(bard.level() == 10);
        CharacterSheet restored(bard.toSaveData(), ClassDefinitionManager::instance());
        check(restored, 3);
        restored.addClassArchetype(CharacterClassType::Bard, "bard.archetype.194fd949468a");
        const auto altered = restored.toView().enhancements.groups;
        assert(std::ranges::none_of(altered, [](const auto &group) { return group.name == "Ispirare Coraggio"; }));
        restored.removeClassArchetype(CharacterClassType::Bard, "bard.archetype.194fd949468a");
        restored.setEnhancementGroupActive(group->id, true);
        check(restored, 3);
        restored.clearFavoredClassBonus(CharacterClassType::Bard, 6);
        check(restored, 2);
        for (int level = 1; level <= 6; ++level)
            restored.selectFavoredClassBonus(CharacterClassType::Bard, level, competence->id);
        check(restored, 2);
        const auto changed = restored.toView().classes.classes.front().features;
        const auto trained = std::ranges::find(changed, "Ispirare Competenza", &ClassFeatureView::name);
        assert(trained != changed.end() && trained->parameters.at(0).value == 11);
        const auto future = std::ranges::find(changed, "Musica Mortale", &ClassFeatureView::name);
        assert(future != changed.end() && future->parameters.empty());
        restored.setEnhancementGroupActive(group->id, false);
        for (const auto &save : restored.toView().savingThrows.savingThrows)
            assert(std::ranges::none_of(save.modifiers.conditionalTotals, [](const auto &bonus) { return bonus.condition == "Contro charme e paura"; }));

        data.classes.classes.front().level = 20;
        CharacterSheet veteran(data, ClassDefinitionManager::instance());
        for (const auto &performance : options)
        {
            if (performance.choiceGroup != option->choiceGroup) continue;
            for (int level = 1; level <= 12; ++level)
            {
                veteran.selectFavoredClassBonus(CharacterClassType::Bard, level, performance.id);
                if (level != 6 && level != 12) continue;
                const auto features = veteran.toView().classes.classes.front().features;
                const auto selected = std::ranges::find(features, performance.name, &ClassFeatureView::name);
                assert(selected != features.end() && selected->parameters.at(0).value == 20 + level / 6);
                if (level == 12)
                    for (const auto &other : features)
                        if (other.id != selected->id && !other.parameters.empty()) assert(other.parameters.at(0).value == 20);
            }
        }
    }

}

int main()
{
    checkSorcererGoodSpells();
    checkOracleRevelations();
    checkPaladinAuras();
    checkClericChannel();
    checkCavalierChallenge();
    checkBardPerformance();
    CharacterSheet sheet;
    sheet.setRace("aasimar");
    test::advanceSheetFixture(sheet, CharacterClassType::Fighter);
    sheet.selectAlternateRacialFeature("aasimar.halo");
    const auto light = sheet.toView().grantedSpells;
    const auto spell = std::ranges::find(light, "light", &GrantedSpellView::spellId);
    assert(spell != light.end() && spell->usage == GrantedSpellUsage::AtWill);
    const auto halo = sheet.toView().enhancements.groups.at(0);
    assert(halo.name == "Aureola" && halo.active);
    sheet.setEnhancementGroupActive(halo.id, false);
    assert(skill(sheet, SkillType::Intimidate).modifiers.conditionalTotals.empty());
    for (int i = 0; i < 2; ++i) assert(sheet.consumeGrantedSpell(spell->id).casterLevel == sheet.level());
    sheet.setEnhancementGroupActive(halo.id, true);
    assert(skill(sheet, SkillType::Intimidate).modifiers.conditionalTotals.at(0).value == 2);
    sheet.removeAlternateRacialFeature("aasimar.halo");

    for (const auto &[trait, spellId] : {std::pair{"aasimar.incorruptible", "corruptionResistance"},
                                         std::pair{"aasimar.immortalSpark", "ageResistanceLesser"}})
    {
        sheet.selectAlternateRacialFeature(trait);
        const auto grant = sheet.toView().grantedSpells.at(0);
        assert(grant.spellId == spellId && grant.remaining == 1 && grant.casterLevel == sheet.level());
        sheet.consumeGrantedSpell(grant.id);
        assert(sheet.toView().grantedSpells.at(0).remaining == 0);
        sheet.removeAlternateRacialFeature(trait);
    }
    sheet.selectAlternateRacialFeature("aasimar.celestialCrusader");
    for (const auto type : {SkillType::KnowledgePlanes, SkillType::Spellcraft})
    {
        const auto check = skill(sheet, type);
        assert(!check.usable && check.effectiveRanks == 0 && check.classSkillBonus == 0);
        assert(check.untrainedConditions.size() == 1);
        assert(check.untrainedConditions.front() == check.modifiers.conditionalTotals.at(0).condition);
    }
    sheet.removeAlternateRacialFeature("aasimar.celestialCrusader");
    assert(skill(sheet, SkillType::Spellcraft).untrainedConditions.empty());

    sheet.setSkillRanks(SkillType::Linguistics, 1);
    sheet.selectAlternateRacialFeature("aasimar.truespeaker");
    assert(sheet.toView().languages.remainingLinguistics == 2);
    sheet.addLanguage("Test", LanguageOrigin::CustomLinguistics);
    sheet.removeAlternateRacialFeature("aasimar.truespeaker");
    assert(sheet.toView().languages.remainingLinguistics == 0);

    sheet.setAbilityBaseValue(AbilityType::Constitution, 30);
    const auto healthy = sheet.toView().hitPoints;
    sheet.addCondition(ConditionEntry({.id = "drain", .conditionId = "negativeLevels", .source = "Test"}));
    assert(sheet.toView().hitPoints.current == healthy.current - 5);
    sheet.selectAlternateRacialFeature("aasimar.deathlessSpirit");
    const auto protectedView = sheet.toView();
    assert(protectedView.hitPoints.max == healthy.max && protectedView.hitPoints.current == healthy.current);
    const auto level = std::ranges::find(protectedView.conditions.conditions, "negativeLevels", &ConditionView::id);
    assert(level != protectedView.conditions.conditions.end() && level->effectiveSeverity == 1);
    CharacterSheet restored(sheet.toSaveData(), ClassDefinitionManager::instance());
    assert(restored.toView().hitPoints.current == healthy.current);
    restored.removeAlternateRacialFeature("aasimar.deathlessSpirit");
    assert(restored.toView().hitPoints.current == healthy.current - 5);
}
