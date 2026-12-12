#pragma once

#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace golarion
{
    enum class FeatType
    {
        General, Combat, Critical, ItemCreation, Metamagic, Teamwork, Style,
        Achievement, Channeling, Grit, Panache, Performance, Racial, Story,
        Mythic, Monster, Stare, HeroPoint, Alignment,
        Conduit, ItemMastery, WeaponMastery, Faction, Meditation, ShieldMastery, ArmorMastery, Origin, Esoteric,
        BloodHex, Familiar, Combination, Betrayal, Trick, Targeting, Damnation, GathlainCourtTitle, Coven
    };

    inline constexpr std::array featTypeNames{
        std::pair{"general", FeatType::General}, std::pair{"combat", FeatType::Combat},
        std::pair{"critical", FeatType::Critical}, std::pair{"itemCreation", FeatType::ItemCreation},
        std::pair{"metamagic", FeatType::Metamagic}, std::pair{"teamwork", FeatType::Teamwork},
        std::pair{"style", FeatType::Style}, std::pair{"achievement", FeatType::Achievement},
        std::pair{"channeling", FeatType::Channeling}, std::pair{"grit", FeatType::Grit},
        std::pair{"panache", FeatType::Panache}, std::pair{"performance", FeatType::Performance},
        std::pair{"racial", FeatType::Racial}, std::pair{"story", FeatType::Story},
        std::pair{"mythic", FeatType::Mythic}, std::pair{"monster", FeatType::Monster},
        std::pair{"stare", FeatType::Stare}, std::pair{"heroPoint", FeatType::HeroPoint},
        std::pair{"alignment", FeatType::Alignment},
        std::pair{"conduit", FeatType::Conduit},
        std::pair{"itemMastery", FeatType::ItemMastery},
        std::pair{"weaponMastery", FeatType::WeaponMastery},
        std::pair{"faction", FeatType::Faction},
        std::pair{"meditation", FeatType::Meditation},
        std::pair{"shieldMastery", FeatType::ShieldMastery},
        std::pair{"armorMastery", FeatType::ArmorMastery},
        std::pair{"origin", FeatType::Origin},
        std::pair{"esoteric", FeatType::Esoteric},
        std::pair{"bloodHex", FeatType::BloodHex},
        std::pair{"familiar", FeatType::Familiar},
        std::pair{"combination", FeatType::Combination},
        std::pair{"betrayal", FeatType::Betrayal},
        std::pair{"trick", FeatType::Trick},
        std::pair{"targeting", FeatType::Targeting},
        std::pair{"damnation", FeatType::Damnation},
        std::pair{"gathlainCourtTitle", FeatType::GathlainCourtTitle},
        std::pair{"coven", FeatType::Coven}
    };

    inline std::string_view featTypeName(FeatType value)
    {
        for (const auto &[key, type] : featTypeNames) if (type == value) return key;
        throw std::invalid_argument("invalid feat type");
    }

    inline FeatType featTypeFromName(std::string_view name)
    {
        for (const auto &[key, type] : featTypeNames) if (name == key) return type;
        throw std::invalid_argument("unknown feat type: " + std::string(name));
    }
}
