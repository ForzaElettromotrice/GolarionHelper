#include "golarion/character/character_sheet.hpp"
#include "golarion/effect/effect_json.hpp"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <nlohmann/json.hpp>

int main()
{
    using namespace golarion;
    using Scope = CreatureClassificationScope;
    const nlohmann::json type{{"id", "type"}, {"type", "creatureTypeGrant"}, {"creatureType", "outsider"}};
    const nlohmann::json subtype{{"id", "subtype"}, {"type", "creatureSubtypeGrant"}, {"creatureType", "humanoid"},
        {"creatureSubtype", "human"}, {"classificationScope", "countsAs"}};
    for (const auto &entry : {type, subtype})
        assert(effectDefinitionToJson(effectDefinitionFromJson(entry)) == entry);
    for (const auto *key : {"creatureType", "creatureSubtype", "classificationScope"})
    {
        auto malformed = subtype;
        malformed[key] = "unknown";
        bool rejected = false;
        try { effectDefinitionFromJson(malformed); }
        catch (const std::invalid_argument &) { rejected = true; }
        assert(rejected);
    }

    CharacterSheet sheet;
    sheet.setRace("aasimar");
    const auto base = sheet.toView().creatureClassification;
    assert(base.types.size() == 1 && base.subtypes.size() == 1);
    assert(base.types.begin()->second.creatureType == CreatureType::Outsider);
    assert(base.types.begin()->second.scope == Scope::Actual);
    assert(base.subtypes.begin()->second.creatureSubtype == CreatureSubtype::Native);
    sheet.selectAlternateRacialFeature("aasimar.scionOfHumanity");
    const auto both = sheet.toView().creatureClassification;
    assert(both.types.size() == 2 && both.subtypes.size() == 2);
    assert(std::ranges::any_of(both.types, [](const auto &entry) {
        return entry.second.creatureType == CreatureType::Humanoid && entry.second.scope == Scope::CountsAs;
    }));
    assert(std::ranges::any_of(both.subtypes, [](const auto &entry) {
        return entry.second.creatureType == CreatureType::Humanoid && entry.second.creatureSubtype == CreatureSubtype::Human &&
            entry.second.scope == Scope::CountsAs;
    }));
    const auto path = std::filesystem::temp_directory_path() / "golarion-creature-classification-test.json";
    sheet.save(path);
    auto restored = CharacterSheet::load(path);
    std::filesystem::remove(path);
    assert(restored.toView().creatureClassification == both);
    restored.removeAlternateRacialFeature("aasimar.scionOfHumanity");
    assert(restored.toView().creatureClassification == base);

    restored.registerCreatureType({"second", "Other source", CreatureType::Outsider});
    restored.registerCreatureSubtype({"second", "Other source", CreatureType::Outsider, CreatureSubtype::Native});
    restored.clearRace();
    const auto remaining = restored.toView().creatureClassification;
    assert(remaining.types.size() == 1 && remaining.types.at("second").source == "Other source");
    assert(remaining.subtypes.size() == 1 && remaining.subtypes.at("second").source == "Other source");
    restored.unregisterCreatureSubtype("second");
    restored.unregisterCreatureType("second");
    assert(restored.toView().creatureClassification == CreatureClassificationView{});
}
