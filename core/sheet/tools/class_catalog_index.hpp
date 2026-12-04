#pragma once

#include "golarion/character/archetype_definition_json.hpp"
#include "golarion/character/class_option_catalog_json.hpp"
#include "golarion/util/string_utils.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <map>
#include <set>

namespace golarion::catalog::authoring
{
    using Json = nlohmann::json;

    struct ClassCatalogIndex
    {
        Json classes = Json::array();
        std::map<std::string, Json> metadata;
    };

    template<typename ReadSet>
    void collectSets(const Json &node, const ReadSet &readSet, std::set<std::string> &needed)
    {
        if (!node.is_structured()) return;
        if (node.contains("optionSet"))
        {
            const auto id = normalize(node.at("optionSet").get<std::string>());
            if (needed.insert(id).second) collectSets(readSet(id), readSet, needed);
        }
        for (const auto &child : node) collectSets(child, readSet, needed);
    }

    template<typename Visit>
    void visitAcquisitions(const std::vector<ClassFeatureProgressionDefinition> &stages, const Visit &visit)
    {
        for (const auto &stage : stages)
        {
            visit(stage);
            for (const auto &choice : stage.choices)
                for (const auto &option : choice.options) visitAcquisitions(option.progression, visit);
        }
    }

    inline ClassCatalogIndex classCatalogIndex(const Json &classes, const Json &allSets, const Json &archetypes)
    {
        std::map<std::string, Json> sets;
        auto allBindings = Json::array();
        for (const auto &set : allSets)
        {
            const auto id = set.at("id").get<std::string>();
            sets.emplace(id, set);
        }
        for (const auto &entry : classes)
            for (const auto &binding : entry.at("bindings"))
            {
                if (binding.at("classType") != entry.at("type")) throw std::invalid_argument("Wrong binding owner");
                allBindings.push_back(binding);
            }
        const auto validated = classDefinitionsWithOptionsFromJson(classes, Json::array({Json{{"bindings", allBindings}, {"optionSets", allSets}}}));
        std::map<CharacterClassType, const ClassDefinition *> byType;
        std::map<CharacterClassType, std::map<std::string, std::string>> acquisitionOwners;
        for (const auto &definition : validated)
        {
            byType.emplace(definition.type, &definition);
            auto &origins = acquisitionOwners[definition.type];
            for (const auto &feature : definition.features)
                visitAcquisitions(feature.progression, [&](const auto &stage) { origins.emplace(stage.id, feature.id); });
        }
        std::map<CharacterClassType, Json> summaries;
        std::set<std::string> ids;
        for (const auto &entry : archetypes)
        {
            const auto archetype = archetypeDefinitionFromJson(entry);
            if (!byType.contains(archetype.classType)) throw std::invalid_argument("Unknown class for archetype: " + archetype.id);
            const auto &owner = *byType.at(archetype.classType);
            if (!ids.insert(archetype.id).second || !archetype.id.starts_with(std::string(characterClassId(owner.type)) + ".archetype."))
                throw std::invalid_argument("Invalid or duplicate catalog archetype ID: " + archetype.id);
            const auto hasFeature = [&](const std::string &id) {
                return std::ranges::any_of(owner.features, [&](const auto &feature) { return feature.id == id; });
            };
            std::set<std::string> affected;
            for (const auto &impact : archetype.affectedFeatures)
            {
                if (!hasFeature(impact.featureId)) throw std::invalid_argument("Unknown affected feature: " + impact.featureId);
                affected.insert(impact.featureId);
            }
            const auto &origins = acquisitionOwners.at(owner.type);
            for (const auto &id : archetype.removedAcquisitionIds)
            {
                const auto source = origins.find(id);
                if (source == origins.end() || !affected.contains(source->second) ||
                    std::ranges::find(archetype.removedFeatureIds, source->second) != archetype.removedFeatureIds.end())
                    throw std::invalid_argument("Invalid archetype acquisition removal: " + id);
            }
            for (const auto &feature : archetype.addedFeatures)
            {
                if (hasFeature(feature.id)) throw std::invalid_argument("Archetype feature ID collides: " + feature.id);
                visitAcquisitions(feature.progression, [&](const auto &stage) {
                    if (origins.contains(stage.id)) throw std::invalid_argument("Archetype acquisition ID collides: " + stage.id);
                });
            }
            summaries[owner.type].push_back({{"id", archetype.id}, {"name", archetype.name}});
        }
        ClassCatalogIndex result;
        for (const auto &entry : classes)
        {
            const auto id = entry.at("type").get<std::string>();
            const auto type = characterClassFromId(id);
            std::set<std::string> needed;
            collectSets(entry.at("bindings"), [&](const std::string &key) -> const Json & { return sets.at(key); }, needed);
            result.metadata[id] = {{"optionSets", needed},
                {"archetypes", summaries.contains(type) ? summaries.at(type) : Json::array()}};
            result.classes.push_back({{"type", id}, {"name", byType.at(type)->name}});
        }
        return result;
    }
}
