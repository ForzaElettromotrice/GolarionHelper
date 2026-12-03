#include "golarion/character/senses.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <stdexcept>
#include <utility>

namespace golarion
{
    namespace
    {
        constexpr std::pair<SenseType, std::string_view> names[] = {
            {SenseType::LowLightVision, "lowLightVision"}, {SenseType::Darkvision, "darkvision"},
            {SenseType::Scent, "scent"}, {SenseType::Tremorsense, "tremorsense"},
            {SenseType::Blindsense, "blindsense"}, {SenseType::Blindsight, "blindsight"}
        };
    }

    std::string_view senseId(SenseType type)
    {
        for (const auto &[sense, id] : names)
            if (sense == type) return id;
        throw std::invalid_argument("unknown sense type");
    }

    SenseType senseFromId(std::string_view id)
    {
        for (const auto &[sense, name] : names)
            if (id == name) return sense;
        throw std::invalid_argument("unknown sense: " + std::string(id));
    }

    Senses::Senses(ResourceManager &resources) : resources_(resources)
    {
        resources_.registerCollectionResource<SenseGrant>(SenseGrantsResource, [this](SenseGrant grant) {
            const auto id = normalize(grant.id);
            grant.id = id;
            grant.source = normalize(grant.source);
            senseId(grant.sense);
            if (grant.rangeUnits && *grant.rangeUnits < 1) throw std::invalid_argument("sense range must be positive");
            if (grant.condition) grant.condition = normalize(*grant.condition);
            if (!grants_.emplace(id, std::move(grant)).second) throw std::invalid_argument("duplicate sense grant: " + id);
        }, [this](std::string_view id) {
            if (!grants_.erase(normalize(id))) throw std::invalid_argument("unknown sense grant");
        });
    }

    Senses::~Senses()
    {
        resources_.unregisterCollectionResource(SenseGrantsResource);
    }

    SensesView Senses::toView() const
    {
        SensesView result;
        for (const auto &[id, grant] : grants_) result[grant.sense].push_back(grant);
        return result;
    }
}
