#include "golarion/character/proficiencies.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <algorithm>
#include <stdexcept>

namespace golarion
{
    constexpr std::pair<WeaponCategory, std::string_view> weaponCategories[] = {
        {WeaponCategory::Simple, "simple"}, {WeaponCategory::Martial, "martial"}, {WeaponCategory::Exotic, "exotic"}
    };

    constexpr std::pair<ArmorProficiency, std::string_view> armorCategories[] = {
        {ArmorProficiency::Light, "light"}, {ArmorProficiency::Medium, "medium"}, {ArmorProficiency::Heavy, "heavy"},
        {ArmorProficiency::Shield, "shield"}, {ArmorProficiency::TowerShield, "towerShield"}
    };

    std::string_view armorProficiencyId(ArmorProficiency category)
    {
        for (const auto &[value, id] : armorCategories)
            if (value == category) return id;
        throw std::invalid_argument("unknown armor proficiency category");
    }

    ArmorProficiency armorProficiencyFromId(std::string_view id)
    {
        for (const auto &[value, name] : armorCategories)
            if (name == id) return value;
        throw std::invalid_argument("unknown armor proficiency category: " + std::string(id));
    }

    std::string armorProficiencyTarget(ArmorProficiency category)
    {
        return "armor.proficiency." + std::string(armorProficiencyId(category));
    }

    std::string_view weaponCategoryId(WeaponCategory category)
    {
        for (const auto &[value, id] : weaponCategories)
            if (value == category) return id;
        throw std::invalid_argument("unknown weapon category");
    }

    WeaponCategory weaponCategoryFromId(std::string_view id)
    {
        for (const auto &[value, name] : weaponCategories)
            if (name == id) return value;
        throw std::invalid_argument("unknown weapon category: " + std::string(id));
    }

    Proficiencies::Proficiencies(ResourceManager &resources) : resources_(resources)
    {
        resources_.registerCollectionResource<ProficiencyGrant>(ProficiencyGrantsResource, [this](ProficiencyGrant grant) {
            grant.id = normalize(grant.id);
            grant.source = normalize(grant.source);
            if (auto *weapon = std::get_if<std::string>(&grant.target)) *weapon = normalize(*weapon);
            else weaponCategoryId(std::get<WeaponCategory>(grant.target));
            if (!grants_.emplace(grant.id, std::move(grant)).second) throw std::invalid_argument("duplicate proficiency grant");
        }, [this](std::string_view id) {
            if (!grants_.erase(normalize(id))) throw std::invalid_argument("unknown proficiency grant");
        });
    }

    Proficiencies::~Proficiencies() { resources_.unregisterCollectionResource(ProficiencyGrantsResource); }

    bool Proficiencies::covers(const WeaponProfile &weapon) const
    {
        return std::ranges::any_of(grants_, [&](const auto &entry) {
            const auto &target = entry.second.target;
            if (const auto *category = std::get_if<WeaponCategory>(&target)) return *category == weapon.category;
            return std::get<std::string>(target) == weapon.weaponId;
        });
    }
}
