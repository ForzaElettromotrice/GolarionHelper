#include "golarion/character/creature_classification.hpp"
#include <stdexcept>
#include <utility>

namespace golarion
{
    namespace
    {
        template<typename Enum, std::size_t N>
        std::string_view toId(Enum value, const std::pair<Enum, std::string_view> (&entries)[N])
        {
            for (const auto &[entry, id] : entries)
                if (entry == value) return id;
            throw std::invalid_argument("Invalid creature classification value");
        }

        template<typename Enum, std::size_t N>
        Enum fromId(std::string_view id, const std::pair<Enum, std::string_view> (&entries)[N])
        {
            for (const auto &[entry, name] : entries)
                if (name == id) return entry;
            throw std::invalid_argument("Unknown creature classification: " + std::string(id));
        }

        constexpr std::pair<CreatureType, std::string_view> creatureTypeNames[] = {
            {CreatureType::Aberration, "aberration"},
            {CreatureType::Animal, "animal"},
            {CreatureType::Construct, "construct"},
            {CreatureType::Dragon, "dragon"},
            {CreatureType::Fey, "fey"},
            {CreatureType::Humanoid, "humanoid"},
            {CreatureType::MagicalBeast, "magicalBeast"},
            {CreatureType::MonstrousHumanoid, "monstrousHumanoid"},
            {CreatureType::Ooze, "ooze"},
            {CreatureType::Outsider, "outsider"},
            {CreatureType::Plant, "plant"},
            {CreatureType::Undead, "undead"},
            {CreatureType::Vermin, "vermin"}
        };

        constexpr std::pair<CreatureSubtype, std::string_view> creatureSubtypeNames[] = {
            {CreatureSubtype::Native, "native"},
            {CreatureSubtype::Extraplanar, "extraplanar"},
            {CreatureSubtype::Human, "human"},
            {CreatureSubtype::Elf, "elf"},
            {CreatureSubtype::Dwarf, "dwarf"},
            {CreatureSubtype::Gnome, "gnome"},
            {CreatureSubtype::Halfling, "halfling"},
            {CreatureSubtype::Orc, "orc"},
            {CreatureSubtype::Goblinoid, "goblinoid"},
            {CreatureSubtype::Reptilian, "reptilian"},
            {CreatureSubtype::Giant, "giant"},
            {CreatureSubtype::Aquatic, "aquatic"},
            {CreatureSubtype::Android, "android"}
        };

        constexpr std::pair<CreatureClassificationScope, std::string_view> classificationScopeNames[] = {
            {CreatureClassificationScope::Actual, "actual"},
            {CreatureClassificationScope::CountsAs, "countsAs"}
        };
    }

    std::string_view creatureTypeId(CreatureType value) { return toId(value, creatureTypeNames); }
    CreatureType creatureTypeFromId(std::string_view id) { return fromId(id, creatureTypeNames); }

    std::string_view creatureSubtypeId(CreatureSubtype value) { return toId(value, creatureSubtypeNames); }
    CreatureSubtype creatureSubtypeFromId(std::string_view id) { return fromId(id, creatureSubtypeNames); }

    std::string_view classificationScopeId(CreatureClassificationScope value) { return toId(value, classificationScopeNames); }
    CreatureClassificationScope classificationScopeFromId(std::string_view id) { return fromId(id, classificationScopeNames); }
}
