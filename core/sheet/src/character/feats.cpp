#include "golarion/character/feats.hpp"

#include "golarion/character/feat_catalog.hpp"
#include "golarion/resource/expression_parser.hpp"
#include "golarion/resource/resource_manager.hpp"
#include "golarion/util/string_utils.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace
{
    struct EffectMutationGuard
    {
        int &depth;
        explicit EffectMutationGuard(int &value) : depth(value) { ++depth; }
        ~EffectMutationGuard() { --depth; }
    };
    constexpr std::string_view BasePrefix = "base.feat.level";

    bool accepts(const golarion::FeatSlotFilter &filter, const golarion::FeatDefinition &feat, const golarion::FeatChoices &choices)
    {
        return std::visit([&](const auto &value)
        {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, golarion::AnyFeat>) return true;
            else if constexpr (std::is_same_v<T, golarion::FeatTypeFilter>)
                return std::find(feat.types.begin(), feat.types.end(), value.type) != feat.types.end();
            else
            {
                if (std::ranges::find(value.ids, feat.id) == value.ids.end()) return false;
                const auto allowed = value.allowedOptions.find(feat.id);
                if (allowed == value.allowedOptions.end()) return true;
                for (const auto &[choice, options] : allowed->second)
                {
                    const auto selected = choices.find(choice);
                    if (selected == choices.end()) return false;
                    for (const auto &id : selected->second)
                        if (std::ranges::find(options, id) == options.end()) return false;
                }
                return true;
            }
        }, filter);
    }
}

namespace golarion
{
    void FeatIdFilter::validate() const
    {
        if (ids.empty()) throw std::invalid_argument("feat slot ID filter must not be empty");
        std::set<std::string> feats;
        for (const auto &id : ids)
            if (normalize(id) != id || !feats.insert(id).second) throw std::invalid_argument("invalid feat ID in slot filter");
        for (const auto &[feat, choices] : allowedOptions)
        {
            if (!feats.contains(feat) || choices.empty()) throw std::invalid_argument("invalid feat in slot choice restriction");
            for (const auto &[choice, options] : choices)
            {
                if (normalize(choice) != choice || options.empty()) throw std::invalid_argument("invalid restricted feat choice");
                std::set<std::string> unique;
                for (const auto &option : options)
                    if (normalize(option) != option || !unique.insert(option).second) throw std::invalid_argument("invalid restricted feat option");
            }
        }
    }

    Feats::Feats(ResourceManager &resourceManager, const FeatCatalog *catalog)
        : catalog_(catalog), resourceManager_(resourceManager), prerequisites_(resourceManager)
    {
        resourceManager_.registerCollectionResource<FeatSlot>(FeatSlotsResource,
            [this](FeatSlot slot) { addSlot(std::move(slot)); },
            [this](std::string_view id) { removeSlot(id); });
        try
        {
            resourceManager_.registerCollectionResource<FeatGrant>(FeatGrantsResource,
                [this](FeatGrant grant) { addGrant(std::move(grant)); },
                [this](std::string_view id) { removeGrant(id); });
        }
        catch (...) { resourceManager_.unregisterCollectionResource(FeatSlotsResource); throw; }
    }

    Feats::~Feats()
    {
        destroying_ = true;
        std::vector<std::string> ids;
        for (const auto &[id, slot] : slots_) ids.push_back(id);
        for (const auto &id : ids)
            if (const auto found = slots_.find(id); found != slots_.end()) clear(found->second);
        resourceManager_.unregisterCollectionResource(FeatGrantsResource);
        resourceManager_.unregisterCollectionResource(FeatSlotsResource);
    }

    void Feats::addGrant(FeatGrant grant)
    {
        const auto id = normalize(grant.id);
        const auto &definition = catalog_ ? catalog_->get(grant.featId) : FeatDefinitionManager::instance().get(grant.featId);
        if (!definition.choices.empty()) throw std::invalid_argument("automatic feat grant requires a feat without choices");
        if (id.starts_with(BasePrefix) || !slots_.emplace(id, SlotState{
            .slot = {.id = id, .source = normalize(grant.source)}, .origin = FeatSlotOrigin::Granted,
            .selected = &definition, .choices = {}, .cleanups = {}}).second)
            throw std::invalid_argument("feat acquisition ID already in use: " + id);
        try { recheckPrerequisites(); }
        catch (...) { clear(slots_.at(id)); slots_.erase(id); throw; }
    }

    void Feats::removeGrant(std::string_view id)
    {
        auto found = slots_.find(normalize(id));
        if (found == slots_.end() || found->second.origin != FeatSlotOrigin::Granted)
            throw std::invalid_argument("feat grant is not registered");
        clear(found->second);
        slots_.erase(found);
        recheckPrerequisites();
    }

    void Feats::addExtraSlot(std::string_view id)
    {
        const auto key = normalize(id);
        if (key.starts_with(BasePrefix)) throw std::invalid_argument("base feat slot IDs are reserved");
        if (slots_.contains(key)) throw std::invalid_argument("feat slot is already registered: " + key);
        slots_.emplace(key, SlotState{.slot = {.id = key, .source = "Talento extra"}, .origin = FeatSlotOrigin::Extra, .choices = {}, .cleanups = {}});
    }

    void Feats::removeExtraSlot(std::string_view id)
    {
        const auto key = normalize(id);
        const auto found = slots_.find(key);
        if (found == slots_.end() || found->second.origin != FeatSlotOrigin::Extra)
            throw std::invalid_argument("extra feat slot is not registered: " + key);
        clear(found->second);
        slots_.erase(key);
        recheckPrerequisites();
    }

    void Feats::clear(SlotState &slot)
    {
        deactivate(slot);
        slot.choices.clear();
        slot.selected = nullptr;
    }

    void Feats::deactivate(SlotState &slot)
    {
        EffectMutationGuard guard(effectMutationDepth_);
        auto cleanups = std::move(slot.cleanups);
        slot.cleanups = {};
        slot.active = false;
        for (auto it = cleanups.rbegin(); it != cleanups.rend(); ++it) (*it)();
    }

    void Feats::addNormalizedSlot(FeatSlot slot)
    {
        const std::string id = slot.id;
        const auto found = slots_.find(id);
        if (found != slots_.end() && !found->second.available)
        {
            // Restore the provider, not a fresh acquisition. Its new restrictions are checked on recheck.
            found->second.slot = std::move(slot);
            found->second.available = true;
            return;
        }
        if (!slots_.emplace(id, SlotState{.slot = std::move(slot), .choices = {}, .cleanups = {}}).second)
            throw std::invalid_argument("feat slot is already registered: " + id);
    }

    void Feats::addSlot(FeatSlot slot)
    {
        slot.id = normalize(slot.id);
        slot.source = normalize(slot.source);
        if (slot.minimumCharacterLevel < 0) throw std::invalid_argument("feat slot minimum character level must not be negative");
        if (slot.id.starts_with(BasePrefix))
            throw std::invalid_argument("base feat slot IDs are reserved");
        std::visit([](auto &filter)
        {
            using T = std::decay_t<decltype(filter)>;
            if constexpr (std::is_same_v<T, FeatIdFilter>)
            {
                for (auto &id : filter.ids) id = normalize(id);
                filter.validate();
            }
        }, slot.filter);
        addNormalizedSlot(std::move(slot));
    }

    void Feats::removeSlot(std::string_view id)
    {
        const auto key = normalize(id);
        if (key.starts_with(BasePrefix)) throw std::invalid_argument("base feat slots are owned by level progression");
        const auto found = slots_.find(key);
        if (found == slots_.end() || !found->second.available) throw std::invalid_argument("feat slot is not registered: " + key);
        auto &slot = found->second;
        if (slot.origin == FeatSlotOrigin::Extra) throw std::invalid_argument("extra feat slots are user-owned");
        if (slot.origin == FeatSlotOrigin::Granted) throw std::invalid_argument("feat acquisition is grant-owned");
        slot.available = false;
        // Never retain callbacks that can refer to a destroyed provider.
        slot.slot.exempts = {};
        deactivate(slot);
        if (!slot.selected) slots_.erase(found);
        recheckPrerequisites();
    }

    void Feats::setLevel(int level, bool retainLegacyFirstLevelSlot)
    {
        if (level < 0) throw std::invalid_argument("feat progression level must not be negative");
        const int baseSlotLevel = retainLegacyFirstLevelSlot && level == 0 ? 1 : level;
        // Build new empty slots before changing any active selection.
        auto additions = std::map<std::string, SlotState>{};
        for (long long n = 1; n <= baseSlotLevel; n += 2)
        {
            const auto id = std::string(BasePrefix) + std::to_string(n);
            if (!slots_.contains(id)) additions.emplace(id, SlotState{.slot = {.id = id, .source = "Avanzamento del personaggio"}, .choices = {}, .cleanups = {}});
        }
        for (long long n = 1; n <= baseSlotLevel_; n += 2)
        {
            if (n > baseSlotLevel)
            {
                const auto id = std::string(BasePrefix) + std::to_string(n);
                auto &slot = slots_.at(id);
                slot.available = false;
                deactivate(slot);
                if (!slot.selected) slots_.erase(id);
            }
        }
        slots_.merge(additions);
        for (long long n = 1; n <= baseSlotLevel; n += 2)
        {
            auto &slot = slots_.at(std::string(BasePrefix) + std::to_string(n));
            slot.available = true;
            slot.slot.source = "Avanzamento del personaggio";
            slot.slot.filter = AnyFeat{};
            slot.slot.exempts = {};
        }
        level_ = level;
        baseSlotLevel_ = baseSlotLevel;
        recheckPrerequisites();
    }

    bool Feats::isAvailable(const SlotState &slot) const
    {
        return slot.available && level_ >= slot.slot.minimumCharacterLevel;
    }

    bool Feats::requirementSatisfied(const FeatRequirementDefinition &requirement, const SlotState &slot, const FeatPrerequisiteContext &context) const
    {
        if (slot.origin == FeatSlotOrigin::Extra) return true;
        if (slot.slot.exempts && slot.slot.exempts(requirement, context)) return true;
        if (requirement.feat)
        {
            for (const auto &[id, candidate] : slots_)
            {
                if (id == context.slotId || !candidate.active || !candidate.selected || candidate.selected->id != requirement.feat->id) continue;
                bool matches = true;
                for (const auto &[requiredChoice, currentChoice] : requirement.feat->matchingChoices)
                {
                    const auto required = candidate.choices.find(requiredChoice);
                    const auto current = context.choices.find(currentChoice);
                    if (required == candidate.choices.end() || current == context.choices.end() ||
                        !std::is_permutation(required->second.begin(), required->second.end(), current->second.begin(), current->second.end()))
                    { matches = false; break; }
                }
                if (matches) return true;
            }
            return false;
        }
        if (!requirement.expression) return true;
        // Discover targets with the same parser that evaluates the expression.
        // Repeated references share one candidate within each evaluation.
        struct UnresolvedTarget { std::string name; };
        std::map<std::string, int> assigned;
        const std::function<bool()> evaluate = [&]()
        {
            try
            {
                return ExpressionParser::evaluate(*requirement.expression, [&](std::string_view name)
                {
                    const auto key = std::string(name);
                    const auto found = assigned.find(key);
                    if (found == assigned.end()) throw UnresolvedTarget{key};
                    return found->second;
                }) != 0;
            }
            catch (const UnresolvedTarget &target)
            {
                for (const auto &candidate : prerequisites_.values(target.name, context))
                {
                    assigned[target.name] = candidate.value;
                    if (evaluate()) { assigned.erase(target.name); return true; }
                }
                assigned.erase(target.name);
                return false;
            }
        };
        return evaluate();
    }

    bool Feats::qualifies(std::string_view slotId, const FeatDefinition &definition, const FeatChoices &choices) const
    {
        const auto found = slots_.find(normalize(slotId));
        if (found == slots_.end()) throw std::invalid_argument("feat slot is not registered");
        const auto &slot = found->second;
        if (!isAvailable(slot) || !accepts(slot.slot.filter, definition, choices)) return false;
        // A non-repeatable grant takes precedence over a saved manual selection.
        // Keep the selection so withdrawing the grant restores its original ownership.
        if (definition.repeatability != FeatRepeatability::Unlimited)
            for (const auto &[id, other] : slots_)
                if (other.origin == FeatSlotOrigin::Granted && other.selected && other.selected->id == definition.id &&
                    (slot.origin != FeatSlotOrigin::Granted || id < slot.slot.id)) return false;
        if (slot.origin == FeatSlotOrigin::Granted) return slot.selected && slot.selected->id == definition.id;
        const FeatPrerequisiteContext context{definition, slot.slot.id, slot.slot.source, choices};
        for (const auto &requirement : definition.requirements)
            if (!requirementSatisfied(requirement, slot, context)) return false;
        if (choices.size() != definition.choices.size()) return false;
        for (const auto &choice : definition.choices)
        {
            const auto selection = choices.find(choice.id);
            if (selection == choices.end() || selection->second.size() != choice.selectionCount) return false;
            std::set<std::string> ids;
            for (const auto &id : selection->second)
            {
                if (!ids.insert(id).second) return false;
                const auto option = std::find_if(choice.options.begin(), choice.options.end(), [&](const auto &value) { return value.id == id; });
                if (option == choice.options.end()) return false;
                for (const auto &requirement : option->requirements)
                    if (!requirementSatisfied(requirement, slot, context)) return false;
            }
        }
        return true;
    }

    void Feats::selectFeat(std::string_view slotId, std::string_view featId, FeatChoices choices)
    {
        recheckPrerequisites();
        select(slotId, featId, std::move(choices), false);
        try { recheckPrerequisites(); }
        catch (...) { clear(slots_.at(normalize(slotId))); throw; }
    }

    void Feats::select(std::string_view slotId, std::string_view featId, FeatChoices choices, bool restoring)
    {
        const auto key = normalize(slotId);
        const auto found = slots_.find(key);
        if (found == slots_.end()) throw std::invalid_argument("feat slot is not registered: " + key);
        auto &slot = found->second;
        if (!restoring && !isAvailable(slot)) throw std::invalid_argument("feat slot is unavailable: " + key);
        if (slot.selected) throw std::invalid_argument("feat slot is occupied; remove its feat first");
        const auto &definition = catalog_ ? catalog_->get(featId) : FeatDefinitionManager::instance().get(featId);
        FeatChoices normalized;
        for (const auto &[id, options] : choices)
        {
            std::vector<std::string> normalizedOptions;
            for (const auto &option : options) normalizedOptions.push_back(normalize(option));
            std::sort(normalizedOptions.begin(), normalizedOptions.end());
            if (!normalized.emplace(normalize(id), std::move(normalizedOptions)).second)
                throw std::invalid_argument("duplicate normalized feat choice ID");
        }
        for (const auto &[id, other] : slots_)
            if (!(restoring && other.origin == FeatSlotOrigin::Granted) && other.selected && other.selected->id == definition.id &&
                (definition.repeatability == FeatRepeatability::Once ||
                 (definition.repeatability == FeatRepeatability::DifferentChoices && other.choices == normalized)))
                throw std::invalid_argument("feat repeatability does not allow this acquisition");
        // Validate structure independently: an acquired feat may lack prerequisites on load.
        if (normalized.size() != definition.choices.size())
            throw std::invalid_argument("invalid feat slot or choices");
        for (const auto &choice : definition.choices)
        {
            const auto selection = normalized.find(choice.id);
            if (selection == normalized.end() || selection->second.size() != choice.selectionCount)
                throw std::invalid_argument("invalid feat choice selection count");
            std::set<std::string> ids;
            for (const auto &id : selection->second)
                if (!ids.insert(id).second || std::none_of(choice.options.begin(), choice.options.end(), [&](const auto &option) { return option.id == id; }))
                    throw std::invalid_argument("invalid feat choice option");
        }
        const bool qualified = !restoring && qualifies(key, definition, normalized);
        if (!qualified && !restoring)
            throw std::invalid_argument("feat selection does not satisfy slot, choice, or prerequisite requirements");
        slot.choices = std::move(normalized);
        slot.selected = &definition;
        try { if (qualified) activate(slot); }
        catch (...) { clear(slot); throw; }
    }

    void Feats::activate(SlotState &slot)
    {
        if (slot.active) return;
        EffectMutationGuard guard(effectMutationDepth_);
        const auto &key = slot.slot.id;
        const auto &definition = *slot.selected;
        const auto &normalized = slot.choices;
        std::vector<EffectApply> applications;
        const auto compile = [&](const auto &effects, const std::string &path)
        {
            for (const auto &effect : effects)
            {
                // Length-prefixed components prevent collisions between dotted IDs.
                const auto part = [](const std::string &value) { return std::to_string(value.size()) + ":" + value; };
                applications.push_back(compileEffect(effect, {.instanceId = "feat:" + part(key) + part(definition.id) + part(path) + part(effectId(effect)), .source = definition.name}));
            }
        };
        compile(definition.effects, "direct");
        for (const auto &choice : definition.choices)
            for (const auto &option : choice.options)
                if (std::find(normalized.at(choice.id).begin(), normalized.at(choice.id).end(), option.id) != normalized.at(choice.id).end())
                    compile(option.effects, std::to_string(choice.id.size()) + ":" + choice.id + option.id);
        std::vector<EffectCleanup> cleanups;
        cleanups.reserve(applications.size());
        try
        {
            for (const auto &apply : applications) cleanups.push_back(apply(resourceManager_));
        }
        catch (...)
        {
            for (auto it = cleanups.rbegin(); it != cleanups.rend(); ++it) (*it)();
            throw;
        }
        slot.cleanups = std::move(cleanups);
        slot.active = true;
    }

    void Feats::recheckPrerequisites()
    {
        // Nested cleanup requests are handled by the next pass of the outer operation.
        if (destroying_ || rechecking_ || effectMutationDepth_ != 0) return;
        rechecking_ = true;
        struct Guard { bool &value; ~Guard() { value = false; } } guard{rechecking_};
        using State = std::vector<std::tuple<std::string, bool, bool>>;
        std::set<State> visited;
        for (;;)
        {
            State state;
            std::vector<std::string> ids;
            for (const auto &[id, slot] : slots_)
            {
                ids.push_back(id);
                state.emplace_back(id, slot.available, slot.active);
            }
            if (!visited.insert(std::move(state)).second)
                throw std::logic_error("feat prerequisites do not converge");

            bool changed = false;
            // Complete dependency loss propagation before trying to reactivate any feat.
            for (const auto &id : ids)
            {
                const auto found = slots_.find(id);
                if (found == slots_.end()) continue;
                auto &slot = found->second;
                if (slot.active && !qualifies(id, *slot.selected, slot.choices))
                {
                    deactivate(slot);
                    changed = true;
                }
            }
            if (changed) continue;

            // Restart from fresh slot IDs after each activation: its effects may grant slots.
            for (const auto &id : ids)
            {
                const auto found = slots_.find(id);
                if (found == slots_.end()) continue;
                auto &slot = found->second;
                if (!slot.active && slot.selected && qualifies(id, *slot.selected, slot.choices))
                {
                    activate(slot);
                    changed = true;
                    break;
                }
            }
            if (!changed) return;
        }
    }

    void Feats::removeFeat(std::string_view slotId)
    {
        const auto found = slots_.find(normalize(slotId));
        if (found == slots_.end()) throw std::invalid_argument("feat slot is not registered");
        if (found->second.origin == FeatSlotOrigin::Granted) throw std::invalid_argument("feat must be removed by its granting source");
        clear(found->second);
        if (!found->second.available) slots_.erase(found);
        recheckPrerequisites();
    }

    FeatsView Feats::toView() const
    {
        FeatsView view;
        for (const auto &[id, slot] : slots_)
        {
            if (!isAvailable(slot) && !slot.selected) continue;
            FeatSlotView slotView{id, slot.slot.source, slot.selected ? std::optional(slot.selected->id) : std::nullopt, std::nullopt, {}, isAvailable(slot), slot.origin};
            std::visit([&](const auto &filter)
            {
                using T = std::decay_t<decltype(filter)>;
                if constexpr (std::is_same_v<T, FeatTypeFilter>) slotView.allowedType = filter.type;
                else if constexpr (std::is_same_v<T, FeatIdFilter>)
                {
                    slotView.allowedFeatIds = filter.ids;
                    slotView.allowedOptions = filter.allowedOptions;
                }
            }, slot.slot.filter);
            if (slot.origin != FeatSlotOrigin::Granted) view.slots.push_back(std::move(slotView));
            else if (!slot.active) continue;
            if (!slot.selected) continue;
            const auto &definition = *slot.selected;
            FeatView feat{id, definition.id, definition.name, definition.description, definition.types, {}, slot.active};
            if (slot.origin == FeatSlotOrigin::Granted) feat.grantedSource = slot.slot.source;
            for (const auto &choice : definition.choices)
            {
                FeatChoiceView choiceView{choice.id, choice.prompt, {}};
                for (const auto &optionId : slot.choices.at(choice.id))
                {
                    const auto option = std::find_if(choice.options.begin(), choice.options.end(), [&](const auto &value) { return value.id == optionId; });
                    choiceView.selectedOptions.push_back({option->id, option->name});
                }
                feat.choices.push_back(std::move(choiceView));
            }
            view.feats.push_back(std::move(feat));
        }
        return view;
    }

    FeatsData Feats::toData() const
    {
        FeatsData data;
        for (const auto &[id, slot] : slots_)
        {
            if (slot.origin == FeatSlotOrigin::Extra) data.extraSlotIds.push_back(id);
            if (slot.selected && slot.origin != FeatSlotOrigin::Granted) data.selections.push_back({id, slot.selected->id, slot.choices});
        }
        return data;
    }

    void Feats::load(const FeatsData &data)
    {
        for (const auto &[id, slot] : slots_)
            if (slot.selected && slot.origin != FeatSlotOrigin::Granted) throw std::invalid_argument("feat loading requires empty slots");
        std::vector<std::string> restored;
        restored.reserve(data.selections.size());
        std::vector<std::string> placeholders;
        placeholders.reserve(data.selections.size());
        std::vector<std::string> extras;
        extras.reserve(data.extraSlotIds.size());
        try
        {
            for (const auto &id : data.extraSlotIds)
            {
                extras.push_back(normalize(id));
                try { addExtraSlot(extras.back()); }
                catch (...) { extras.pop_back(); throw; }
            }
            for (const auto &selection : data.selections)
            {
                const auto key = normalize(selection.slotId);
                if (!slots_.contains(key))
                {
                    placeholders.push_back(key);
                    slots_.emplace(key, SlotState{.slot = {.id = key, .source = "Fonte non disponibile"}, .available = false, .choices = {}, .cleanups = {}});
                }
                // Store the ID before applying effects so allocation cannot break rollback.
                restored.push_back(key);
                try { select(restored.back(), selection.featId, selection.choices, true); }
                catch (...) { restored.pop_back(); throw; }
            }
            recheckPrerequisites();
        }
        catch (...)
        {
            for (auto it = restored.rbegin(); it != restored.rend(); ++it) clear(slots_.at(*it));
            for (const auto &id : placeholders) slots_.erase(id);
            for (const auto &id : extras) slots_.erase(id);
            throw;
        }
    }
    std::vector<PendingChoice> Feats::pendingChoices() const
    {
        std::vector<PendingChoice> result;
        for (const auto &[id, slot] : slots_)
            if (isAvailable(slot) && !slot.selected)
                result.push_back({FeatSlotChoiceReference{id}, "Seleziona un talento", 1, slot.origin != FeatSlotOrigin::Extra});
        return result;
    }

}
