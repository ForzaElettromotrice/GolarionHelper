#pragma once

#include "golarion/view/enhancements_view.hpp"
#include "golarion/effect/effect_compiler.hpp"
#include <memory>

namespace golarion
{
    class EnhancementGroup final
    {
    public:
        EnhancementGroup(ResourceManager &resources, EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId = {});
        ~EnhancementGroup();
        EnhancementGroup(const EnhancementGroup &) = delete;
        EnhancementGroup &operator=(const EnhancementGroup &) = delete;
        void add(EffectDefinition definition);
        void remove(std::string_view id);
        void setActive(bool active);
        bool active() const { return data_.active; }
        EnhancementGroupData toData() const;
        EnhancementGroupView toView() const;

    private:
        bool effectsEditable() const;
        void requireEditableEffects() const;
        void appendEffect(EffectDefinition definition);
        void deactivate();
        ResourceManager &resources_;
        EnhancementGroupData data_;
        std::function<std::string(std::string_view)> effectInstanceId_;
        std::vector<EffectCleanup> cleanups_;
    };

    class Enhancements final
    {
    public:
        explicit Enhancements(ResourceManager &resources);
        ~Enhancements();
        EffectCleanup grantGroup(EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId);
        bool groupActive(std::string_view id) const;
        void clearIndependentGroups();
        void restoreActiveClassGroups(const std::vector<std::string> &ids);
        void addGroup(EnhancementGroupDefinition definition);
        void removeGroup(std::string_view id);
        void add(std::string_view groupId, EffectDefinition definition);
        void remove(std::string_view groupId, std::string_view id);
        void setGroupActive(std::string_view groupId, bool active);
        EnhancementsData toData() const;
        EnhancementsView toView() const;

    private:
        enum class GroupOwner { Independent, Race, Class };
        struct Group { std::string id; std::unique_ptr<EnhancementGroup> instance; GroupOwner owner; };
        void insertGroup(EnhancementGroupDefinition definition, std::function<std::string(std::string_view)> effectInstanceId, GroupOwner owner);
        EnhancementGroup &group(std::string_view id);
        ResourceManager &resources_;
        std::vector<Group> groups_;
    };
}
