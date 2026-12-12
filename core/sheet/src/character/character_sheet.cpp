#include <iterator>
#include "golarion/character/character_sheet.hpp"
#include "golarion/util/string_utils.hpp"

#include "conditions/condition_factories.hpp"
#include "golarion/persistence/json.hpp"
#include "golarion/character/prepared_spellcasting.hpp"
#include "golarion/character/spontaneous_spellcasting.hpp"
#include "golarion/character/flexible_spellcasting.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace
{
    template<class Update, class Cast> golarion::SpellCastResult castAndUpdate(Update update, Cast cast)
    {
        golarion::SpellCastResult result;
        try { result = cast(); }
        catch (...)
        {
            // Export can fail after the slot or source uses have been spent.
            update();
            throw;
        }
        update();
        return result;
    }

    template<class Casting> Casting &castingAs(golarion::Spellcastings &castings, std::string_view id)
    {
        auto *casting = dynamic_cast<Casting *>(&castings.get(id));
        if (!casting) throw std::invalid_argument("operation is not supported by this spellcasting mode");
        return *casting;
    }
    std::size_t abilityIndex(golarion::AbilityType type)
    {
        switch (type)
        {
            case golarion::AbilityType::Strength:
                return 0;
            case golarion::AbilityType::Dexterity:
                return 1;
            case golarion::AbilityType::Constitution:
                return 2;
            case golarion::AbilityType::Intelligence:
                return 3;
            case golarion::AbilityType::Wisdom:
                return 4;
            case golarion::AbilityType::Charisma:
                return 5;
        }

        throw std::invalid_argument("unknown ability type");
    }

    void validateCharacterImage(const golarion::CharacterImage &image)
    {
        if (image.bytes.empty()) throw std::invalid_argument("character image data cannot be empty");
        switch (image.format)
        {
            case golarion::CharacterImageFormat::Png:
            case golarion::CharacterImageFormat::Jpeg:
            case golarion::CharacterImageFormat::WebP:
                return;
        }
        throw std::invalid_argument("unknown character image format");
    }
}

namespace golarion
{
    CharacterSheet::~CharacterSheet()
    {
        // Release independent consumers while class and racial providers are still alive.
        enhancements_.clearIndependentGroups();
    }

    void CharacterSheet::addEnhancementGroup(EnhancementGroupDefinition data)
    {
        enhancements_.addGroup(std::move(data));
        update();
    }

    void CharacterSheet::removeEnhancementGroup(std::string_view groupId)
    {
        enhancements_.removeGroup(groupId);
        update();
    }

    void CharacterSheet::addEnhancement(std::string_view groupId, EffectDefinition data)
    {
        enhancements_.add(groupId, std::move(data));
        update();
    }

    void CharacterSheet::removeEnhancement(std::string_view groupId, std::string_view id)
    {
        enhancements_.remove(groupId, id);
        update();
    }

    std::vector<std::string> CharacterSheet::modifierResourceNames() const
    {
        return resourceManager_.modifierResourceNames();
    }

    std::vector<std::string> CharacterSheet::contributionResourceNames() const
    {
        return resourceManager_.contributionResourceNames();
    }

    std::vector<std::string> CharacterSheet::expressionTargetNames() const
    {
        return resourceManager_.expressionTargetNames();
    }

    void CharacterSheet::setEnhancementGroupActive(std::string_view groupId, bool active)
    {
        enhancements_.setGroupActive(groupId, active);
        update();
    }

    void CharacterSheet::addContainer(ContainerDefinition definition)
    {
        inventory_->addContainer(std::move(definition));
        update();
    }

    void CharacterSheet::addCustomSpellDefinition(SpellDefinition definition)
    {
        spellCatalog_.add(std::move(definition));
    }

    void CharacterSheet::addCustomItemDefinition(ItemDefinition definition)
    {
        itemCatalog_.add(std::move(definition));
    }

    void CharacterSheet::addItem(ItemInstanceDefinition definition, std::optional<std::string> containerId)
    {
        inventory_->addItem(std::move(definition), std::move(containerId));
        update();
    }

    void CharacterSheet::equipItem(std::string_view itemId)
    {
        inventory_->equip(itemId);
        update();
    }

    void CharacterSheet::unequipItem(std::string_view itemId, std::optional<std::string> containerId)
    {
        inventory_->unequip(itemId, std::move(containerId));
        update();
    }

    void CharacterSheet::moveItem(std::string_view itemId, std::optional<std::string> containerId)
    {
        inventory_->moveItem(itemId, std::move(containerId));
        update();
    }

    void CharacterSheet::reorderItem(std::string_view itemId, std::optional<std::string_view> beforeItemId)
    {
        inventory_->reorderItem(itemId, beforeItemId);
    }

    void CharacterSheet::setItemQuantity(std::string_view itemId, int quantity)
    {
        inventory_->setItemQuantity(itemId, quantity);
        update();
    }

    void CharacterSheet::removeItem(std::string_view itemId)
    {
        inventory_->removeItem(itemId);
        update();
    }

    void CharacterSheet::addSpellToRepertoire(std::string_view castingId, std::string_view spellId)
    {
        spellcastings_.get(castingId).addToRepertoire(spellId);
        update();
    }

    void CharacterSheet::removeSpellFromRepertoire(std::string_view castingId, std::string_view spellId)
    {
        spellcastings_.get(castingId).removeFromRepertoire(spellId);
        update();
    }

    void CharacterSheet::selectRepertoireSpell(std::string_view castingId, RepertoireSelectionDefinition selection)
    {
        spellcastings_.get(castingId).selectRepertoireSpell(std::move(selection));
        update();
    }

    void CharacterSheet::removeRepertoireSelection(std::string_view castingId, RepertoireSelectionDefinition selection)
    {
        spellcastings_.get(castingId).removeRepertoireSelection(std::move(selection));
        update();
    }

    void CharacterSheet::prepareSpell(std::string_view castingId, const std::vector<SpellSlotId> &slots, const SpellPreparationDefinition &definition)
    {
        castingAs<PreparedSpellcasting>(spellcastings_, castingId).prepare(slots, definition);
        update();
    }

    void CharacterSheet::prepareFlexibleSpell(std::string_view castingId, const SpellSlotId &preparation, const SpellPreparationDefinition &definition)
    {
        castingAs<FlexibleSpellcasting>(spellcastings_, castingId).prepare(preparation, definition);
        update();
    }

    SpellCastResult CharacterSheet::consumePreparedSpell(std::string_view castingId, const SpellSlotId &slot, const PreparedSpellConsumptionDefinition &definition)
    {
        return castAndUpdate([this] { update(); }, [&] { return castingAs<PreparedSpellcasting>(spellcastings_, castingId).consume(slot, definition); });
    }

    SpellCastResult CharacterSheet::castCantrip(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition)
    {
        return castAndUpdate([this] { update(); }, [&] { return castingAs<SpontaneousSpellcasting>(spellcastings_, castingId).castCantrip(definition); });
    }

    SpellCastPreview CharacterSheet::previewCantrip(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition)
    {
        const auto evaluation = castingAs<SpontaneousSpellcasting>(spellcastings_, castingId).previewCantrip(definition);
        return {spellcastings_.arcaneFailurePercent(castingId, evaluation), evaluation.savingThrow, evaluation.casterLevel, evaluation.concentration, evaluation.spellPenetration};
    }

    SpellCastResult CharacterSheet::castFlexibleCantrip(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition)
    {
        return castAndUpdate([this] { update(); }, [&] { return castingAs<FlexibleSpellcasting>(spellcastings_, castingId).castCantrip(definition); });
    }

    SpellCastPreview CharacterSheet::previewFlexibleCantrip(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition)
    {
        const auto evaluation = castingAs<FlexibleSpellcasting>(spellcastings_, castingId).previewCantrip(definition);
        return {spellcastings_.arcaneFailurePercent(castingId, evaluation), evaluation.savingThrow, evaluation.casterLevel, evaluation.concentration, evaluation.spellPenetration};
    }

    SpellCastResult CharacterSheet::consumeSpontaneousSpell(std::string_view castingId, const SpellSlotId &slot, const SpontaneousSpellConsumptionDefinition &definition)
    {
        return castAndUpdate([this] { update(); }, [&] { return castingAs<SpontaneousSpellcasting>(spellcastings_, castingId).consume(slot, definition); });
    }

    SpellCastResult CharacterSheet::consumeFlexibleSpell(std::string_view castingId, const SpellSlotId &slot, const FlexibleSpellConsumptionDefinition &definition)
    {
        return castAndUpdate([this] { update(); }, [&] { return castingAs<FlexibleSpellcasting>(spellcastings_, castingId).consume(slot, definition); });
    }

    void CharacterSheet::clearSpellSlot(std::string_view castingId, const SpellSlotId &slot)
    {
        auto &casting = spellcastings_.get(castingId);
        if (auto *prepared = dynamic_cast<PreparedSpellcasting *>(&casting)) prepared->clear(slot);
        else if (auto *spontaneous = dynamic_cast<SpontaneousSpellcasting *>(&casting)) spontaneous->clear(slot);
        else if (auto *flexible = dynamic_cast<FlexibleSpellcasting *>(&casting)) flexible->clearSlot(slot);
        else throw std::invalid_argument("unknown spellcasting mode");
        update();
    }

    void CharacterSheet::clearFlexiblePreparation(std::string_view castingId, const SpellSlotId &preparation)
    {
        castingAs<FlexibleSpellcasting>(spellcastings_, castingId).clearPreparation(preparation);
        update();
    }

    void CharacterSheet::resetSpellSlots(std::string_view castingId)
    {
        auto &casting = spellcastings_.get(castingId);
        if (auto *prepared = dynamic_cast<PreparedSpellcasting *>(&casting)) prepared->load({});
        else if (auto *spontaneous = dynamic_cast<SpontaneousSpellcasting *>(&casting)) spontaneous->load({});
        else if (auto *flexible = dynamic_cast<FlexibleSpellcasting *>(&casting)) flexible->load({});
        else throw std::invalid_argument("unknown spellcasting mode");
        update();
    }

    int CharacterSheet::spellPreparationSlotCount(std::string_view castingId, const SpellSlotId &slot, const SpellPreparationDefinition &definition)
    {
        auto &casting = spellcastings_.get(castingId);
        if (const auto *prepared = dynamic_cast<PreparedSpellcasting *>(&casting)) return prepared->preparationSlotCount(slot, definition);
        if (const auto *flexible = dynamic_cast<FlexibleSpellcasting *>(&casting))
        {
            flexible->validatePreparation(slot, definition);
            return 1;
        }
        throw std::invalid_argument("casting does not support preparation");
    }

    bool CharacterSheet::hasSpellConversions(std::string_view castingId)
    {
        return castingAs<PreparedSpellcasting>(spellcastings_, castingId).hasConversions();
    }

    SpellCastPreview CharacterSheet::previewSpellConsumption(std::string_view castingId, const SpellSlotId &slot, const std::variant<PreparedSpellConsumptionDefinition, SpontaneousSpellConsumptionDefinition, FlexibleSpellConsumptionDefinition> &definition)
    {
        const auto evaluation = std::visit([&](const auto &value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, PreparedSpellConsumptionDefinition>)
                return castingAs<PreparedSpellcasting>(spellcastings_, castingId).validateConsumption(slot, value);
            else if constexpr (std::is_same_v<T, SpontaneousSpellConsumptionDefinition>)
                return castingAs<SpontaneousSpellcasting>(spellcastings_, castingId).validateConsumption(slot, value);
            else
                return castingAs<FlexibleSpellcasting>(spellcastings_, castingId).validateConsumption(slot, value);
        }, definition);
        return {spellcastings_.arcaneFailurePercent(castingId, evaluation), evaluation.savingThrow, evaluation.casterLevel, evaluation.concentration, evaluation.spellPenetration};
    }

    CharacterSheet::CharacterSheet(const ClassDefinitionManager &classDefinitions)
        : actionManager_(resourceManager_),
          reminderManager_(resourceManager_),
          abilityChecks_(resourceManager_),
          baseAttackBonus_(resourceManager_),
          abilities_{
              AbilityScore(AbilityType::Strength),
              AbilityScore(AbilityType::Dexterity),
              AbilityScore(AbilityType::Constitution),
              AbilityScore(AbilityType::Intelligence),
              AbilityScore(AbilityType::Wisdom),
              AbilityScore(AbilityType::Charisma)
          },
          strikes_(resourceManager_),
          attackRoutines_(resourceManager_, actionManager_, strikes_),
          attacks_(attackRoutines_, strikes_),
          combatManeuvers_(resourceManager_),
          hitPoints_(resourceManager_),
          initiative_(resourceManager_),
          armorClass_(resourceManager_),
          skills_(resourceManager_),
          savingThrows_(resourceManager_),
          specialDefenses_(resourceManager_),
          movement_(resourceManager_),
          carryingCapacity_(resourceManager_),
          encumbrance_(resourceManager_, carryingCapacity_),
          sizeManager_(resourceManager_),
          languages_(resourceManager_, [this] { return skills_.skill(SkillType::Linguistics).toSaveData().ranks; }),
          senses_(resourceManager_),
          spellcastings_(resourceManager_, &spellCatalog_),
          grantedSpells_(resourceManager_, &spellCatalog_),
          favoredClasses_(resourceManager_),
          feats_(resourceManager_, &featCatalog_),
          conditionManager_(resourceManager_),
          enhancements_(resourceManager_),
          race_(resourceManager_, enhancements_),
          classes_(resourceManager_, favoredClasses_, classDefinitions)
    {
        for (AbilityScore &abilityScore : abilities_)
        {
            abilityScore.registerResources(resourceManager_);
        }
        resourceManager_.registerTarget("level", [this]
        {
            return level();
        });
        resourceManager_.registerCollectionResource<CreatureTypeGrant>(CreatureTypesResource,
            [this](CreatureTypeGrant grant) { registerCreatureType(std::move(grant)); },
            [this](std::string_view id) { unregisterCreatureType(id); });
        resourceManager_.registerCollectionResource<CreatureSubtypeGrant>(CreatureSubtypesResource,
            [this](CreatureSubtypeGrant grant) { registerCreatureSubtype(std::move(grant)); },
            [this](std::string_view id) { unregisterCreatureSubtype(id); });
        registerCanonicalConditions(conditionManager_);
        feats_.setLevel(level());
        hitPoints_.connectConditionEntries();
        inventory_.emplace(resourceManager_, itemCatalog_);
        update();
    }

    CharacterSheet::CharacterSheet(const CharacterSheetSaveData &data, const ClassDefinitionManager &classDefinitions) : CharacterSheet(classDefinitions)
    {
        if (data.formatVersion != CharacterSheetSaveData::CurrentFormatVersion)
        {
            throw std::invalid_argument("unsupported character sheet format version: " + std::to_string(data.formatVersion));
        }
        if (data.abilities.size() != AbilityCount)
        {
            throw std::invalid_argument("character sheet save must contain exactly six abilities");
        }

        std::array<bool, AbilityCount> loadedAbilities{};
        for (const AbilitySaveData &abilityData : data.abilities)
        {
            const std::size_t index = abilityIndex(abilityData.type);
            if (loadedAbilities[index])
            {
                throw std::invalid_argument("ability is duplicated in character sheet save");
            }

            abilities_[index].setBaseValue(abilityData.baseValue);
            loadedAbilities[index] = true;
        }

        for (const auto &definition : data.customFeatDefinitions) featCatalog_.add(definition);
        for (const auto &definition : data.customSpellDefinitions) spellCatalog_.add(definition);
        if (data.portrait) validateCharacterImage(*data.portrait);
        if (data.token) validateCharacterImage(*data.token);
        portrait_ = data.portrait;
        token_ = data.token;
        notes_ = data.notes;
        identity_ = CharacterIdentity(data.identity);
        classes_.load(data.classes);
        feats_.setLevel(level());
        race_.load(data.race);
        skills_.load(data.skills);
        attacks_.load(data.attacks);
        conditionManager_.load(data.conditions);
        for (const auto &definition : data.customItemDefinitions) itemCatalog_.add(definition);
        inventory_->load(data.inventory);
        classes_.loadFavoredClasses(data.classes.favoredClasses);
        for (const auto &group : data.enhancements.groups)
            enhancements_.addGroup({group.id, group.name, group.enhancements, group.active, group.description, group.origin});
        enhancements_.restoreActiveClassGroups(data.enhancements.activeClassGroups);
        feats_.load(data.feats);
        hitPoints_.load(data.hitPoints);
        languages_.load(data.languages);
        spellcastings_.load(data.spellcastings);
        // Active catalog traits can introduce new grants since this sheet was saved.
        grantedSpells_.load(data.grantedSpells, GrantedSpells::MissingUsage::KeepInitialCapacity);
        update();
    }

    CharacterSheet CharacterSheet::load(const std::filesystem::path &path, const ClassDefinitionManager &classDefinitions)
    {
        return CharacterSheet(persistence::loadFromFile(path), classDefinitions);
    }

    void CharacterSheet::setPortrait(CharacterImage image)
    {
        validateCharacterImage(image);
        portrait_ = std::move(image);
    }

    void CharacterSheet::clearPortrait() { portrait_.reset(); }
    const std::optional<CharacterImage> &CharacterSheet::portrait() const { return portrait_; }

    void CharacterSheet::setToken(CharacterImage image)
    {
        validateCharacterImage(image);
        token_ = std::move(image);
    }

    void CharacterSheet::clearToken() { token_.reset(); }
    const std::optional<CharacterImage> &CharacterSheet::token() const { return token_; }

    void CharacterSheet::setNotes(std::string notes)
    {
        notes_ = std::move(notes);
    }

    void CharacterSheet::setName(std::string_view name)
    {
        identity_.setName(name);
    }

    SpellCastResult CharacterSheet::consumeGrantedSpell(std::string_view id) { return castAndUpdate([this] { update(); }, [&] { return grantedSpells_.consume(id); }); }
    void CharacterSheet::refillGrantedSpell(std::string_view id) { grantedSpells_.refill(id); }
    void CharacterSheet::restoreGrantedSpell(std::string_view id, int amount) { grantedSpells_.restore(id, amount); }
    void CharacterSheet::refillItemUsagePool(std::string_view itemId, std::string_view poolId) { inventory_->refillUsagePool(itemId, poolId); }
    void CharacterSheet::restoreItemUsagePool(std::string_view itemId, std::string_view poolId, int amount) { inventory_->restoreUsagePool(itemId, poolId, amount); }

    void CharacterSheet::setPlayerName(std::string_view playerName)
    {
        identity_.setPlayerName(playerName);
    }

    void CharacterSheet::setAlignment(std::optional<Alignment> alignment)
    {
        identity_.setAlignment(alignment);
        update();
    }

    void CharacterSheet::setDeity(std::optional<std::string> deity)
    {
        identity_.setDeity(std::move(deity));
        update();
    }

    void CharacterSheet::setHomeland(std::optional<std::string> homeland)
    {
        identity_.setHomeland(std::move(homeland));
    }

    void CharacterSheet::setGender(std::optional<std::string> gender)
    {
        identity_.setGender(std::move(gender));
    }

    void CharacterSheet::setAge(std::optional<int> age)
    {
        identity_.setAge(age);
        update();
    }

    void CharacterSheet::setHeightCentimeters(std::optional<int> heightCentimeters)
    {
        identity_.setHeightCentimeters(heightCentimeters);
    }

    void CharacterSheet::setWeightGrams(std::optional<std::int64_t> weightGrams)
    {
        identity_.setWeightGrams(weightGrams);
        update();
    }

    void CharacterSheet::setHair(std::optional<std::string> hair)
    {
        identity_.setHair(std::move(hair));
    }

    void CharacterSheet::setEyes(std::optional<std::string> eyes)
    {
        identity_.setEyes(std::move(eyes));
    }

    void CharacterSheet::setAppearance(std::optional<std::string> appearance)
    {
        identity_.setAppearance(std::move(appearance));
    }

    void CharacterSheet::registerCreatureType(CreatureTypeGrant grant)
    {
        grant.id = normalize(grant.id);
        grant.source = normalize(grant.source);
        creatureTypeId(grant.creatureType);
        classificationScopeId(grant.scope);
        if (!creatureClassification_.types.try_emplace(grant.id, std::move(grant)).second)
            throw std::invalid_argument("Duplicate creature type grant");
    }

    void CharacterSheet::unregisterCreatureType(std::string_view id)
    {
        if (!creatureClassification_.types.erase(normalize(id)))
            throw std::invalid_argument("Unknown creature type grant");
    }

    void CharacterSheet::registerCreatureSubtype(CreatureSubtypeGrant grant)
    {
        grant.id = normalize(grant.id);
        grant.source = normalize(grant.source);
        creatureTypeId(grant.creatureType);
        creatureSubtypeId(grant.creatureSubtype);
        classificationScopeId(grant.scope);
        if (!creatureClassification_.subtypes.try_emplace(grant.id, std::move(grant)).second)
            throw std::invalid_argument("Duplicate creature subtype grant");
    }

    void CharacterSheet::unregisterCreatureSubtype(std::string_view id)
    {
        if (!creatureClassification_.subtypes.erase(normalize(id)))
            throw std::invalid_argument("Unknown creature subtype grant");
    }

    void CharacterSheet::setRace(std::string_view raceDefinitionId)
    {
        race_.setRace(raceDefinitionId);
        update();
    }

    void CharacterSheet::clearRace()
    {
        race_.clearRace();
        update();
    }

    void CharacterSheet::addCustomFeatDefinition(FeatDefinition definition)
    {
        featCatalog_.add(std::move(definition));
    }

    void CharacterSheet::addExtraFeatSlot(std::string_view slotId)
    {
        feats_.addExtraSlot(slotId);
    }

    void CharacterSheet::removeExtraFeatSlot(std::string_view slotId)
    {
        feats_.removeExtraSlot(slotId);
        update();
    }

    void CharacterSheet::selectFeat(std::string_view slotId, std::string_view featId, FeatChoices choices)
    {
        feats_.selectFeat(slotId, featId, std::move(choices));
        update();
    }

    void CharacterSheet::removeFeat(std::string_view slotId)
    {
        feats_.removeFeat(slotId);
        update();
    }

    void CharacterSheet::update(bool initializeHitPoints)
    {
        // A feat can change maximum HP; unconsciousness can in turn change Dexterity.
        for (int pass = 0; pass < 16; ++pass)
        {
            feats_.recheckPrerequisites();
            if (!hitPoints_.reconcileConditionEntries(initializeHitPoints))
            {
                encumbrance_.synchronizeEffects();
                return;
            }
        }
        throw std::logic_error("feat and hit point conditions do not converge");
    }

    void CharacterSheet::recheckFeatPrerequisites()
    {
        update();
    }

    void CharacterSheet::addLanguage(std::string_view languageId, LanguageOrigin origin)
    {
        languages_.add(languageId, origin);
    }

    void CharacterSheet::removeLanguage(std::string_view languageId)
    {
        languages_.remove(languageId);
    }

    void CharacterSheet::selectAlternateRacialFeature(std::string_view featureId)
    {
        race_.selectAlternateFeature(featureId);
        update();
    }

    void CharacterSheet::removeAlternateRacialFeature(std::string_view featureId)
    {
        race_.removeAlternateFeature(featureId);
        update();
    }

    void CharacterSheet::setRacialChoice(std::string_view elementId, std::string_view choiceId, std::vector<std::string> optionIds)
    {
        race_.setChoice(elementId, choiceId, std::move(optionIds));
        update();
    }

    void CharacterSheet::setAbilityBaseValue(AbilityType type, int baseValue)
    {
        ability(type).setBaseValue(baseValue);
        update(type == AbilityType::Constitution);
    }

    void CharacterSheet::addTemporaryHitPoints(std::string source, int amount)
    {
        hitPoints_.addTemporary(std::move(source), amount, std::nullopt);
    }

    void CharacterSheet::heal(int amount)
    {
        hitPoints_.heal(amount);
        update();
    }

    void CharacterSheet::removeTemporaryHitPoints(std::string_view source)
    {
        hitPoints_.removeTemporary(source);
    }

    void CharacterSheet::damage(int amount, DamageLethality lethality)
    {
        hitPoints_.damage(amount, lethality);
        update();
    }

    void CharacterSheet::setSkillRanks(SkillType type, int ranks)
    {
        skills_.setRanks(type, ranks);
        update();
    }

    void CharacterSheet::addSkillSpecialization(SkillType type, const SkillSpecializationDefinition &definition)
    {
        skills_.addSpecialization(type, definition);
        update();
    }

    void CharacterSheet::removeSkillSpecialization(SkillType type, const std::string &specializationId)
    {
        skills_.removeSpecialization(type, specializationId);
        update();
    }

    void CharacterSheet::setSkillSpecializationRanks(SkillType type, const std::string &specializationId, int ranks)
    {
        skills_.setSpecializationRanks(type, specializationId, ranks);
        update();
    }

    void CharacterSheet::addCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        skills_.addCustomClassSkill(type, std::move(specializationId));
        update();
    }

    void CharacterSheet::removeCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        skills_.removeCustomClassSkill(type, std::move(specializationId));
        update();
    }

    void CharacterSheet::createAttack(const AttackDefinition &definition)
    {
        attacks_.create(definition);
    }

    void CharacterSheet::removeAttack(std::string_view attackId)
    {
        attacks_.remove(attackId);
    }

    void CharacterSheet::renameAttack(std::string_view attackId, std::string_view name)
    {
        attacks_.rename(attackId, name);
    }

    void CharacterSheet::reorderAttack(std::string_view attackId, std::optional<std::string_view> beforeAttackId)
    {
        attacks_.reorder(attackId, beforeAttackId);
    }

    void CharacterSheet::assignStrikeToAttack(std::string_view attackId, std::string_view slotId, std::string_view strikeGrantId)
    {
        attacks_.assignStrike(attackId, slotId, strikeGrantId);
    }

    void CharacterSheet::unassignStrikeFromAttack(std::string_view attackId, std::string_view slotId)
    {
        attacks_.unassignStrike(attackId, slotId);
    }

    void CharacterSheet::addCondition(ConditionEntry entry)
    {
        conditionManager_.addManualEntry(std::move(entry));
        update();
    }

    void CharacterSheet::removeCondition(std::string_view entryId)
    {
        conditionManager_.removeManualEntry(entryId);
        update();
    }

    void CharacterSheet::addMoney(CoinDenomination denomination, int quantity, std::string_view containerId)
    {
        inventory_->addMoney(denomination, quantity, containerId);
        update();
    }

    void CharacterSheet::removeMoney(CoinDenomination denomination, int quantity, std::string_view containerId)
    {
        inventory_->removeMoney(denomination, quantity, containerId);
        update();
    }

    CharacterSheetView CharacterSheet::toView()
    {
        return toView(StrikeCalculationContext{});
    }

    CharacterSheetView CharacterSheet::toView(const StrikeCalculationContext &strikeContext)
    {
        auto reminders = reminderManager_.toView();
        languages_.appendReminders(reminders);
        std::vector<AbilityView> abilityViews;
        abilityViews.reserve(abilities_.size());

        for (const AbilityScore &abilityScore : abilities_)
        {
            abilityViews.push_back(abilityScore.toView(resourceManager_));
        }

        return CharacterSheetView{
            .identity = identity_.toView(),
            .race = race_.toView(),
            .creatureClassification = creatureClassification_,
            .feats = feats_.toView(),
            .languages = languages_.toView(),
            .senses = senses_.toView(),
            .grantedSpells = grantedSpells_.toView(),
            .actions = actionManager_.toView(),
            .reminders = std::move(reminders),
            .abilities = std::move(abilityViews),
            .baseAttackBonus = baseAttackBonus_.toView(),
            .strikes = strikes_.toView(strikeContext),
            .attackRoutines = attackRoutines_.toView(),
            .attacks = attacks_.toView(strikeContext),
            .combatManeuvers = combatManeuvers_.toView(),
            .hitPoints = hitPoints_.toView(),
            .initiative = initiative_.toView(),
            .armorClass = armorClass_.toView(),
            .savingThrows = savingThrows_.toView(),
            .specialDefenses = specialDefenses_.toView(),
            .skills = skills_.toView(),
            .movement = movement_.toView(),
            .carryingCapacity = carryingCapacity_.toView(),
            .encumbrance = encumbrance_.toView(),
            .inventory = inventory_->toView(),
            .size = sizeManager_.toView(),
            .conditions = conditionManager_.toView(),
            .classes = classes_.toView(),
            .spellcastings = spellcastings_.toView(),
            .enhancements = enhancements_.toView(),
            .customItemDefinitions = itemCatalog_.customDefinitions(),
            .customSpellDefinitions = spellCatalog_.customDefinitions(),
            .customFeatDefinitions = featCatalog_.customDefinitions(),
            .notes = notes_
        };
    }

    CharacterSheetSaveData CharacterSheet::toSaveData() const
    {
        std::vector<AbilitySaveData> abilityData;
        abilityData.reserve(abilities_.size());

        for (const AbilityScore &abilityScore : abilities_)
        {
            abilityData.push_back(abilityScore.toSaveData());
        }

        return CharacterSheetSaveData{
            .formatVersion = CharacterSheetSaveData::CurrentFormatVersion,
            .identity = identity_.toSaveData(),
            .race = race_.toSaveData(),
            .abilities = std::move(abilityData),
            .hitPoints = hitPoints_.toSaveData(),
            .skills = skills_.toSaveData(),
            .attacks = attacks_.toData(),
            .conditions = conditionManager_.toSaveData(),
            .inventory = inventory_->toSaveData(),
            .feats = feats_.toData(),
            .languages = languages_.toData(),
            .spellcastings = spellcastings_.toData(),
            .grantedSpells = grantedSpells_.toData(),
            .classes = classes_.toData(),
            .enhancements = enhancements_.toData(),
            .customItemDefinitions = itemCatalog_.customDefinitions(),
            .customSpellDefinitions = spellCatalog_.customDefinitions(),
            .customFeatDefinitions = featCatalog_.customDefinitions(),
            .portrait = portrait_,
            .token = token_,
            .notes = notes_
        };
    }

    void CharacterSheet::save(const std::filesystem::path &path) const
    {
        persistence::saveToFile(toSaveData(), path);
    }

    AbilityScore &CharacterSheet::ability(AbilityType type)
    {
        return abilities_[abilityIndex(type)];
    }

    int CharacterSheet::level() const
    {
        return classes_.level();
    }

    void CharacterSheet::addClassArchetype(CharacterClassType type, const std::string &archetypeId)
    {
        classes_.addArchetype(type, archetypeId);
        update();
    }

    void CharacterSheet::removeClassArchetype(CharacterClassType type, const std::string &archetypeId)
    {
        classes_.removeArchetype(type, archetypeId);
        update();
    }

    void CharacterSheet::addClassLevel(CharacterClassType type, std::optional<int> hitDieResult)
    {
        if (std::ranges::any_of(pendingChoices(), [](const PendingChoice &choice) { return choice.blocksAdvancement; }))
            throw std::invalid_argument("cannot advance while required choices are incomplete");
        classes_.addLevel(type, hitDieResult);
        feats_.setLevel(level());
        update(hitDieResult.has_value());
    }

    void CharacterSheet::removeClassLevel(CharacterClassType type)
    {
        classes_.removeLevel(type);
        feats_.setLevel(level());
        update();
    }

    void CharacterSheet::setFavoredClass(CharacterClassType type) { setFavoredClasses({type}); }

    void CharacterSheet::setFavoredClasses(std::set<CharacterClassType> types)
    {
        classes_.setFavoredClasses(std::move(types));
        update();
    }

    void CharacterSheet::selectFavoredClassBonus(CharacterClassType type, int classLevel, std::string optionId)
    {
        classes_.selectFavoredClassBonus(type, classLevel, std::move(optionId));
        update(true);
    }

    void CharacterSheet::clearFavoredClassBonus(CharacterClassType type, int classLevel)
    {
        classes_.clearFavoredClassBonus(type, classLevel);
        update();
    }

    void CharacterSheet::setClassHitDieResult(CharacterClassType type, int classLevel, int result)
    {
        classes_.setHitDieResult(type, classLevel, result);
        update(true);
    }

    void CharacterSheet::selectClassOption(CharacterClassType type, const ClassOptionDefinition &definition)
    {
        classes_.selectOption(type, definition);
        update();
    }

    void CharacterSheet::unselectClassOption(CharacterClassType type, const ClassOptionDefinition &definition)
    {
        classes_.unselectOption(type, definition);
        update();
    }
    std::vector<PendingChoice> CharacterSheet::pendingChoices()
    {
        auto result = identity_.pendingChoices();
        const auto append = [&](std::vector<PendingChoice> choices)
        {
            result.insert(result.end(), std::make_move_iterator(choices.begin()), std::make_move_iterator(choices.end()));
        };
        append(race_.pendingChoices());
        append(classes_.pendingChoices());
        append(feats_.pendingChoices());
        append(skills_.pendingChoices());
        append(languages_.pendingChoices());
        append(spellcastings_.pendingChoices());
        return result;
    }

}
