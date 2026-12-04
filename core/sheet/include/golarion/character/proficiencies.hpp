#pragma once

#include <map>
#include <string>
#include <string_view>
#include <variant>

namespace golarion
{
    class ResourceManager;
    enum class WeaponCategory { Simple, Martial, Exotic };
    std::string_view weaponCategoryId(WeaponCategory category);
    WeaponCategory weaponCategoryFromId(std::string_view id);

    enum class ArmorProficiency { Light, Medium, Heavy, Shield, TowerShield };
    inline constexpr ArmorProficiency ArmorProficiencies[] = {ArmorProficiency::Light, ArmorProficiency::Medium, ArmorProficiency::Heavy, ArmorProficiency::Shield, ArmorProficiency::TowerShield};
    std::string_view armorProficiencyId(ArmorProficiency category);
    ArmorProficiency armorProficiencyFromId(std::string_view id);
    std::string armorProficiencyTarget(ArmorProficiency category);

    struct ArmorProficiencyGrant
    {
        std::string id;
        std::string source;
        ArmorProficiency armorCategory;
        bool operator==(const ArmorProficiencyGrant &) const = default;
    };

    inline constexpr std::string_view ArmorProficiencyGrantsResource = "armor.proficiencyGrants";

    struct WeaponProfile
    {
        std::string weaponId;
        WeaponCategory category;
    };

    struct ProficiencyGrant
    {
        std::string id;
        std::string source;
        // A category or the base weapon's catalog ID, shared by all its variants.
        std::variant<WeaponCategory, std::string> target;
        bool operator==(const ProficiencyGrant &) const = default;
    };

    inline constexpr std::string_view ProficiencyGrantsResource = "proficiencies.grants";
    class Proficiencies final
    {
    public:
        explicit Proficiencies(ResourceManager &resources);
        ~Proficiencies();
        Proficiencies(const Proficiencies &) = delete;
        Proficiencies &operator=(const Proficiencies &) = delete;
        bool covers(const WeaponProfile &weapon) const;
        const std::map<std::string, ProficiencyGrant> &grants() const { return grants_; }

    private:
        ResourceManager &resources_;
        std::map<std::string, ProficiencyGrant> grants_;
    };
}
