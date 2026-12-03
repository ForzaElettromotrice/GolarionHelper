#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace golarion
{
    class ResourceManager;
    enum class SenseType { LowLightVision, Darkvision, Scent, Tremorsense, Blindsense, Blindsight };
    std::string_view senseId(SenseType type);
    SenseType senseFromId(std::string_view id);

    struct SenseGrant
    {
        std::string id;
        std::string source;
        SenseType sense;
        std::optional<int> rangeUnits;
        std::optional<std::string> condition;
        bool operator==(const SenseGrant &) const = default;
    };

    using SensesView = std::map<SenseType, std::vector<SenseGrant>>;
    inline constexpr std::string_view SenseGrantsResource = "senses.grants";

    class Senses final
    {
    public:
        explicit Senses(ResourceManager &resources);
        ~Senses();
        Senses(const Senses &) = delete;
        Senses &operator=(const Senses &) = delete;
        SensesView toView() const;

    private:
        ResourceManager &resources_;
        std::map<std::string, SenseGrant> grants_;
    };
}
