#include "race_catalog_fixture.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/effect/effect_compiler.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/resource/resource_manager.hpp"

#include <nlohmann/json.hpp>
#include <cassert>
#include <filesystem>

int main()
{
    golarion::test::loadRaceFixtures();
    using namespace golarion;
    ResourceManager resources;
    Senses senses(resources);
    nlohmann::json effect{{"type", "senseGrant"}, {"id", "vibration"}, {"sense", "tremorsense"},
        {"rangeUnits", 6}, {"condition", "Solo sulla pietra"}};
    const auto definition = effectDefinitionFromJson(effect);
    assert(effectDefinitionToJson(definition) == effect);
    const auto removeFirst = compileEffect(definition, {"one", "Razza"})(resources);
    effect["rangeUnits"] = 12;
    effect.erase("condition");
    const auto removeSecond = compileEffect(effectDefinitionFromJson(effect), {"two", "Oggetto"})(resources);
    const auto grants = senses.toView().at(SenseType::Tremorsense);
    assert(grants.size() == 2 && grants[0].rangeUnits == 6 && grants[0].condition == "Solo sulla pietra");
    assert(grants[1].rangeUnits == 12 && !grants[1].condition);
    removeSecond();
    assert(senses.toView().at(SenseType::Tremorsense).front() == grants.front());
    removeFirst();
    assert(senses.toView().empty());

    for (const auto &invalid : {nlohmann::json{{"rangeUnits", 0}}, nlohmann::json{{"sense", "unknown"}}})
    {
        auto malformed = effect;
        malformed.update(invalid);
        bool rejected = false;
        try { effectDefinitionFromJson(malformed); }
        catch (const std::invalid_argument &) { rejected = true; }
        assert(rejected);
    }

    CharacterSheet sheet;
    sheet.setRace("reptoid");
    const auto view = sheet.toView().senses;
    assert(view.size() == 1 && view.at(SenseType::LowLightVision).size() == 1);
    const auto path = std::filesystem::temp_directory_path() / "golarion-senses-test.json";
    sheet.save(path);
    auto restored = CharacterSheet::load(path);
    std::filesystem::remove(path);
    assert(restored.toView().senses == view);
    restored.setRace("human");
    assert(restored.toView().senses.empty());
}
