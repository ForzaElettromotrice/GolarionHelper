#include "race_catalog_fixture.hpp"
#include "golarion/character/race_definition_json.hpp"
#include "golarion/character/race_definition_manager.hpp"

#include <nlohmann/json.hpp>

#include <cassert>
#include <set>
#include <stdexcept>
#include <variant>
#include <vector>

namespace
{
    template<typename Function>
    bool throwsInvalidArgument(Function function)
    {
        try
        {
            function();
            return false;
        }
        catch (const std::invalid_argument &)
        {
            return true;
        }
    }

    nlohmann::json minimalRaceJson()
    {
        using Json = nlohmann::json;
        return Json{
            {"id", "test"},
            {"name", "Razza di prova"},
            {"qualities", Json::array({Json{
                {"id", "test.quality"},
                {"name", "Qualità"},
                {"description", "Qualità di prova."}
            }})},
            {"standardFeatures", Json::array({Json{
                {"id", "test.standard"},
                {"name", "Tratto standard"},
                {"description", "Tratto standard di prova."}
            }})},
            {"alternateFeatures", Json::array()}
        };
    }
}

int main()
{
    golarion::test::loadRaceFixtures();
    using namespace golarion;
    using Json = nlohmann::json;

    RaceDefinitionManager &manager = RaceDefinitionManager::instance();
    assert(&manager == &RaceDefinitionManager::instance());
    auto views = manager.listRaces();
    assert(!views.empty());
    std::set<std::string> ids;
    std::string previousId;
    for (const auto &view : views)
    {
        assert(ids.insert(view.id).second);
        assert(previousId.empty() || previousId < view.id);
        previousId = view.id;
        const auto &definition = manager.get(view.id);
        assert(view.name == definition.name);
        const auto alternatives = manager.alternateFeaturesView(view.id);
        assert(alternatives.size() == definition.alternateFeatures.size());
        for (std::size_t index = 0; index < alternatives.size(); ++index)
        {
            const auto &alternative = alternatives[index];
            const auto &feature = definition.alternateFeatures[index];
            assert(alternative.id == feature.id && alternative.name == feature.name);
            assert(alternative.description == feature.description && alternative.replaces == feature.replaces);
        }
    }
    const auto originalName = views.front().name;
    const auto originalId = views.front().id;
    views.front().name = "Changed snapshot";
    assert(manager.get(originalId).name == originalName);
    assert(manager.listRaces().front().name == originalName);

    const RaceDefinition &human = manager.get(" human ");
    auto alternatives = manager.alternateFeaturesView(" human ");
    assert(alternatives.size() == 21);
    const auto alternateId = alternatives.front().id;
    const auto alternateName = alternatives.front().name;
    alternatives.front().name = "Changed snapshot";
    assert(manager.alternateFeaturesView("human").front().id == alternateId);
    assert(manager.alternateFeaturesView("human").front().name == alternateName);
    assert(throwsInvalidArgument([&manager] { manager.alternateFeaturesView("missing"); }));
    assert(&human == &manager.get("human"));
    assert(human.id == "human");
    assert(human.name == "Umano");
    assert(human.qualities.size() == 6);
    assert(human.standardFeatures.size() == 2);
    assert(human.alternateFeatures.size() == 21);

    assert(human.qualities[0].id == "human.type");
    assert(human.qualities[0].effects.size() == 2);
    assert(std::get<CarryingBodyTypeEffectDefinition>(human.qualities[0].effects[0]).type == CarryingBodyType::Biped);
    assert(std::get<SizeBaseEffectDefinition>(human.qualities[1].effects[0]).category == SizeCategory::Medium);
    const MovementGrantEffectDefinition &speed = std::get<MovementGrantEffectDefinition>(human.qualities[2].effects[0]);
    assert(speed.type == MovementType::Land);
    assert(speed.baseSpeedExpression == "6");
    assert(speed.affectedByArmor);
    assert(speed.affectedByLoad);
    assert(speed.supportsRunning);

    const RacialChoiceDefinition &abilityChoice = human.qualities[3].choices[0];
    assert(abilityChoice.id == "ability");
    assert(abilityChoice.selectionCount == 1);
    assert(abilityChoice.options.size() == 6);
    const ModifierEffectDefinition &strengthBonus = std::get<ModifierEffectDefinition>(abilityChoice.options[0].effects[0]);
    assert(strengthBonus.resource == "str");
    assert(strengthBonus.bonusType == BonusType::Racial);
    assert(strengthBonus.expression == "2");
    assert(std::get<LanguageGrantEffectDefinition>(human.qualities[4].effects[0]).languageId == "common");
    const auto &skilled = std::get<ContributionEffectDefinition>(human.standardFeatures[0].effects[0]);
    assert(skilled.resource == "skill.ranks.max" && skilled.expression == "@level");
    assert(std::holds_alternative<AnyFeat>(std::get<FeatSlotGrantEffectDefinition>(human.standardFeatures[1].effects[0]).filter));

    const RacialElementDefinition &dualTalent = human.alternateFeatures[0];
    assert(dualTalent.id == "human.dualTalent");
    assert(dualTalent.choices[0].selectionCount == 2);
    assert((dualTalent.replaces == std::vector<std::string>{"human.abilityScores", "human.skilled", "human.bonusFeat"}));

    assert(throwsInvalidArgument([&manager]
    {
        static_cast<void>(manager.get("missing"));
    }));

    Json duplicateElement = minimalRaceJson();
    duplicateElement["standardFeatures"][0]["id"] = "test.quality";
    assert(throwsInvalidArgument([&duplicateElement]
    {
        static_cast<void>(raceDefinitionFromJson(duplicateElement));
    }));

    Json unknownReplacement = minimalRaceJson();
    unknownReplacement["alternateFeatures"].push_back(Json{
        {"id", "test.alternate"},
        {"name", "Tratto alternativo"},
        {"description", "Tratto alternativo di prova."},
        {"replaces", {"test.missing"}}
    });
    assert(throwsInvalidArgument([&unknownReplacement]
    {
        static_cast<void>(raceDefinitionFromJson(unknownReplacement));
    }));

    Json invalidChoice = minimalRaceJson();
    invalidChoice["qualities"][0]["choices"] = Json::array({Json{
        {"id", "choice"},
        {"prompt", "Scegli due opzioni"},
        {"selectionCount", 2},
        {"options", Json::array({Json{
            {"id", "only"},
            {"name", "Unica opzione"}
        }})}
    }});
    assert(throwsInvalidArgument([&invalidChoice]
    {
        static_cast<void>(raceDefinitionFromJson(invalidChoice));
    }));

    Json duplicateEffects = minimalRaceJson();
    duplicateEffects["qualities"][0]["effects"] = Json::array({
        Json{{"id", "reminder"}, {"type", "reminder"}, {"message", "Primo."}},
        Json{{"id", "reminder"}, {"type", "reminder"}, {"message", "Secondo."}}
    });
    assert(throwsInvalidArgument([&duplicateEffects]
    {
        static_cast<void>(raceDefinitionFromJson(duplicateEffects));
    }));

    return 0;
}
