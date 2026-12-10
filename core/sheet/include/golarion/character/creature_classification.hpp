#pragma once

#include <map>
#include <string>
#include <string_view>

namespace golarion
{
    enum class CreatureType { Aberration, Animal, Construct, Dragon, Fey, Humanoid, MagicalBeast, MonstrousHumanoid, Ooze, Outsider, Plant, Undead, Vermin };
    std::string_view creatureTypeId(CreatureType value);
    CreatureType creatureTypeFromId(std::string_view id);

    enum class CreatureSubtype { Native, Extraplanar, Human, Elf, Dwarf, Gnome, Halfling, Orc, Goblinoid, Reptilian, Giant, Aquatic, Android };
    std::string_view creatureSubtypeId(CreatureSubtype value);
    CreatureSubtype creatureSubtypeFromId(std::string_view id);

    enum class CreatureClassificationScope { Actual, CountsAs };
    std::string_view classificationScopeId(CreatureClassificationScope value);
    CreatureClassificationScope classificationScopeFromId(std::string_view id);

    struct CreatureTypeGrant
    {
        std::string id;
        std::string source;
        CreatureType creatureType;
        CreatureClassificationScope scope = CreatureClassificationScope::Actual;
        bool operator==(const CreatureTypeGrant &) const = default;
    };

    struct CreatureSubtypeGrant
    {
        std::string id;
        std::string source;
        CreatureType creatureType;
        CreatureSubtype creatureSubtype;
        CreatureClassificationScope scope = CreatureClassificationScope::Actual;
        bool operator==(const CreatureSubtypeGrant &) const = default;
    };

    struct CreatureClassificationView
    {
        std::map<std::string, CreatureTypeGrant> types;
        std::map<std::string, CreatureSubtypeGrant> subtypes;
        bool operator==(const CreatureClassificationView &) const = default;
    };

    inline constexpr std::string_view CreatureTypesResource = "creature.types";
    inline constexpr std::string_view CreatureSubtypesResource = "creature.subtypes";
}
