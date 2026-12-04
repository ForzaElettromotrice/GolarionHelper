#include "golarion/character/enhancements.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/resource/resource_manager.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>

namespace golarion
{
    namespace
    {
        std::string key(std::string_view value) { return std::to_string(value.size()) + ":" + std::string(value); }
        std::string source(std::string_view id) { return "enhancement.group." + key(normalize(id)); }
        std::optional<int> numericValue(const EffectDefinition &effect, ResourceManager &resources)
        {
            return std::visit([&](const auto &definition) -> std::optional<int>
            {
                using T = std::decay_t<decltype(definition)>;
                if constexpr (std::is_same_v<T, ContributionEffectDefinition> || std::is_same_v<T, ModifierEffectDefinition>)
                {
                    const int value = resources.evaluateExpression(definition.expression);
                    if constexpr (std::is_same_v<T, ModifierEffectDefinition>)
                        if (value < 0) throw std::invalid_argument("enhancement modifier magnitude must not be negative");
                    return value;
                }
                else return std::nullopt;
            }, effect);
        }
    }

    std::string enhancementEffectId(std::string_view groupId, std::string_view effectId)
    {
        return source(groupId) + key(normalize(effectId));
    }

    EnhancementGroup::EnhancementGroup(ResourceManager &resources, EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId)
        : resources_(resources), data_{normalize(definition.id), normalize(definition.name), {}, false, std::move(definition.description), std::move(definition.origin)},
          effectInstanceId_(std::move(effectInstanceId))
    {
        if (!effectInstanceId_) effectInstanceId_ = [this](std::string_view id) { return enhancementEffectId(data_.id, id); };
        if (data_.origin)
        {
            switch (data_.origin->type)
            {
            case EnhancementOriginType::Custom: case EnhancementOriginType::Spell:
            case EnhancementOriginType::Item: case EnhancementOriginType::Ability: break;
            default: throw std::invalid_argument("unknown enhancement origin type");
            }
            if (data_.origin->definitionId) data_.origin->definitionId = normalize(*data_.origin->definitionId);
            if (data_.origin->sourceSheetId) data_.origin->sourceSheetId = normalize(*data_.origin->sourceSheetId);
        }
        for (auto &effect : definition.enhancements) appendEffect(std::move(effect));
        setActive(definition.active);
    }

    EnhancementGroup::~EnhancementGroup() { deactivate(); }

    void EnhancementGroup::deactivate()
    {
        while (!cleanups_.empty())
        {
            cleanups_.back()();
            cleanups_.pop_back();
        }
        data_.active = false;
    }

    void EnhancementGroup::setActive(bool active)
    {
        if (active == data_.active) return;
        if (!active) { deactivate(); return; }
        cleanups_.reserve(data_.enhancements.size());
        try
        {
            for (const auto &effect : data_.enhancements)
            {
                auto apply = compileEffect(effect, {effectInstanceId_(effectId(effect)), source(data_.id)});
                cleanups_.push_back(apply(resources_));
                numericValue(effect, resources_);
            }
            data_.active = true;
        }
        catch (...) { deactivate(); throw; }
    }

    bool EnhancementGroup::effectsEditable() const
    {
        return !data_.active && (!data_.origin || data_.origin->type == EnhancementOriginType::Custom);
    }

    void EnhancementGroup::requireEditableEffects() const
    {
        if (effectsEditable()) return;
        if (data_.active) throw std::invalid_argument("cannot edit an active enhancement group");
        throw std::invalid_argument("cannot edit a source-generated enhancement group");
    }

    void EnhancementGroup::add(EffectDefinition definition)
    {
        requireEditableEffects();
        appendEffect(std::move(definition));
    }

    void EnhancementGroup::appendEffect(EffectDefinition definition)
    {
        // Reuse the shared structural schema; resource references are checked on activation.
        definition = effectDefinitionFromJson(effectDefinitionToJson(definition));
        const auto id = effectId(definition);
        if (std::ranges::any_of(data_.enhancements, [&](const auto &entry) { return effectId(entry) == id; }))
            throw std::invalid_argument("duplicate enhancement ID: " + id);
        compileEffect(definition, {effectInstanceId_(id), source(data_.id)});
        data_.enhancements.push_back(std::move(definition));
    }

    void EnhancementGroup::remove(std::string_view id)
    {
        requireEditableEffects();
        const auto normalized = normalize(id);
        const auto found = std::ranges::find_if(data_.enhancements, [&](const auto &effect) { return effectId(effect) == normalized; });
        if (found == data_.enhancements.end()) throw std::invalid_argument("unknown enhancement ID");
        data_.enhancements.erase(found);
    }

    EnhancementGroupData EnhancementGroup::toData() const { return data_; }

    EnhancementGroupView EnhancementGroup::toView() const
    {
        EnhancementGroupView view{data_.id, data_.name, {}, data_.active, data_.description, data_.origin, effectsEditable()};
        for (const auto &effect : data_.enhancements)
            view.enhancements.push_back({effect, data_.active ? numericValue(effect, resources_) : std::nullopt});
        return view;
    }

    Enhancements::Enhancements(ResourceManager &resources) : resources_(resources)
    {
        resources_.registerCollectionResource<EnhancementGroupDefinition>(ClassEnhancementsResource,
            [this](EnhancementGroupDefinition group) { insertGroup(std::move(group), {}, GroupOwner::Class); },
            [this](std::string_view id) {
                const auto found = std::ranges::find(groups_, id, &Group::id);
                if (found == groups_.end() || found->owner != GroupOwner::Class) throw std::invalid_argument("unknown class enhancement group");
                groups_.erase(found);
            });
    }
    Enhancements::~Enhancements()
    {
        while (!groups_.empty()) groups_.pop_back();
        resources_.unregisterCollectionResource(ClassEnhancementsResource);
    }

    void Enhancements::restoreActiveClassGroups(const std::vector<std::string> &ids)
    {
        for (const auto &id : ids)
        {
            const auto found = std::ranges::find(groups_, id, &Group::id);
            if (found == groups_.end() || found->owner != GroupOwner::Class) throw std::invalid_argument("unknown saved class enhancement group");
            found->instance->setActive(true);
        }
    }

    EnhancementGroup &Enhancements::group(std::string_view id)
    {
        const auto normalized = normalize(id);
        const auto found = std::ranges::find(groups_, normalized, &Group::id);
        if (found == groups_.end()) throw std::invalid_argument("unknown enhancement group ID");
        return *found->instance;
    }

    void Enhancements::addGroup(EnhancementGroupDefinition definition)
    {
        insertGroup(std::move(definition), {}, GroupOwner::Independent);
    }

    EffectCleanup Enhancements::grantGroup(EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId)
    {
        EffectCleanup cleanup = [this, id = normalize(definition.id)] { groups_.erase(std::ranges::find(groups_, id, &Group::id)); };
        insertGroup(std::move(definition), std::move(effectInstanceId), GroupOwner::Race);
        return cleanup;
    }

    bool Enhancements::groupActive(std::string_view id) const
    {
        const auto found = std::ranges::find(groups_, id, &Group::id);
        if (found == groups_.end()) throw std::invalid_argument("unknown enhancement group ID");
        return found->instance->active();
    }

    void Enhancements::clearIndependentGroups()
    {
        for (auto index = groups_.size(); index > 0; --index)
            if (groups_[index - 1].owner == GroupOwner::Independent) groups_.erase(groups_.begin() + (index - 1));
    }

    void Enhancements::insertGroup(EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId, GroupOwner owner)
    {
        const auto id = normalize(definition.id);
        if (std::ranges::find(groups_, id, &Group::id) != groups_.end()) throw std::invalid_argument("duplicate enhancement group ID");
        groups_.reserve(groups_.size() + 1);
        auto instance = std::make_unique<EnhancementGroup>(resources_, std::move(definition), std::move(effectInstanceId));
        groups_.push_back({id, std::move(instance), owner});
    }

    void Enhancements::removeGroup(std::string_view id)
    {
        const auto found = std::ranges::find(groups_, normalize(id), &Group::id);
        if (found == groups_.end()) throw std::invalid_argument("unknown enhancement group ID");
        if (found->owner != GroupOwner::Independent) throw std::invalid_argument("cannot remove a granted enhancement group");
        groups_.erase(found);
    }
    void Enhancements::add(std::string_view groupId, EffectDefinition definition) { group(groupId).add(std::move(definition)); }
    void Enhancements::remove(std::string_view groupId, std::string_view id) { group(groupId).remove(id); }
    void Enhancements::setGroupActive(std::string_view groupId, bool active) { group(groupId).setActive(active); }

    EnhancementsData Enhancements::toData() const
    {
        EnhancementsData data;
        for (const auto &group : groups_)
        {
            if (group.owner == GroupOwner::Independent) data.groups.push_back(group.instance->toData());
            else if (group.owner == GroupOwner::Class && group.instance->active()) data.activeClassGroups.push_back(group.id);
        }
        return data;
    }

    EnhancementsView Enhancements::toView() const
    {
        EnhancementsView view;
        for (const auto &group : groups_) view.groups.push_back(group.instance->toView());
        return view;
    }
}
