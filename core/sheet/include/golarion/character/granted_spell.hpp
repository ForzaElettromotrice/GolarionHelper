#pragma once

#include "golarion/resource/usage_pool.hpp"
#include <memory>
#include <string>

namespace golarion
{
    class ResourceManager;
    class SpellCatalog;
    enum class GrantedSpellUsage { Limited, AtWill, Constant, SharedPool };

    struct GrantedSpellDefinition
    {
        std::string id;
        std::string source;
        std::string spellId;
        std::string casterLevelExpression;
        GrantedSpellUsage usage;
        int capacity = 0;
        std::shared_ptr<UsagePool> pool{};
        int cost = 1;
    };

    struct GrantedSpellView
    {
        std::string id;
        std::string source;
        std::string spellId;
        GrantedSpellUsage usage;
        std::optional<int> capacity;
        std::optional<int> remaining;
        int cost;
        int casterLevel;
    };

    class GrantedSpell final
    {
    public:
        explicit GrantedSpell(GrantedSpellDefinition definition, const SpellCatalog *catalog = nullptr);
        GrantedSpell(const GrantedSpell &) = delete;
        GrantedSpell &operator=(const GrantedSpell &) = delete;
        GrantedSpell(GrantedSpell &&) = default;
        GrantedSpell &operator=(GrantedSpell &&) = default;
        void consume();
        void refill();
        void restore(int amount);
        GrantedSpellView toView(ResourceManager &resources) const;
    private:
        friend class GrantedSpells;
        GrantedSpellDefinition definition_;
    };
}
