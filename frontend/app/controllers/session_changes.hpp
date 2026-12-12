#pragma once
#include "golarion/character/character_sheet.hpp"
#include <nlohmann/json.hpp>

namespace sheet_ui
{
    // Records one user gesture without mutating a client-side character.
    class SessionChanges
    {
    public:
        nlohmann::json actions = nlohmann::json::array();
        nlohmann::json fallback = nullptr;
        void addClassLevel(golarion::CharacterClassType type, std::optional<int> hitDieResult = std::nullopt);
        void removeClassLevel(golarion::CharacterClassType type);
        void setClassHitDieResult(golarion::CharacterClassType type, int classLevel, int result);
        void setFavoredClasses(std::set<golarion::CharacterClassType> types);
        void selectFavoredClassBonus(golarion::CharacterClassType type, int classLevel, std::string optionId);
        void addClassArchetype(golarion::CharacterClassType type, const std::string &archetypeId);
        void removeClassArchetype(golarion::CharacterClassType type, const std::string &archetypeId);
        void addEnhancementGroup(golarion::EnhancementGroupDefinition data);
        void removeEnhancementGroup(std::string_view groupId);
        void addEnhancement(std::string_view groupId, golarion::EffectDefinition data);
        void removeEnhancement(std::string_view groupId, std::string_view id);
        void setEnhancementGroupActive(std::string_view groupId, bool active);
        void selectClassOption(golarion::CharacterClassType type, const golarion::ClassOptionDefinition &definition);
        void unselectClassOption(golarion::CharacterClassType type, const golarion::ClassOptionDefinition &definition);
        void setNotes(std::string notes);
        void setPortrait(golarion::CharacterImage image);
        void setToken(golarion::CharacterImage image);
        void clearPortrait();
        void clearToken();
        void setName(std::string_view name);
        void setPlayerName(std::string_view playerName);
        void setAlignment(std::optional<golarion::Alignment> alignment);
        void setHomeland(std::optional<std::string> homeland);
        void setGender(std::optional<std::string> gender);
        void setAge(std::optional<int> age);
        void setHeightCentimeters(std::optional<int> heightCentimeters);
        void setWeightGrams(std::optional<std::int64_t> weightGrams);
        void setHair(std::optional<std::string> hair);
        void setEyes(std::optional<std::string> eyes);
        void setAppearance(std::optional<std::string> appearance);
        void setRace(std::string_view raceDefinitionId);
        void addExtraFeatSlot(std::string_view slotId);
        void removeExtraFeatSlot(std::string_view slotId);
        void selectFeat(std::string_view slotId, std::string_view featId, golarion::FeatChoices choices = {});
        void removeFeat(std::string_view slotId);
        void addLanguage(std::string_view languageId, golarion::LanguageOrigin origin);
        void removeLanguage(std::string_view languageId);
        void addSpellToRepertoire(std::string_view castingId, std::string_view spellId);
        void selectRepertoireSpell(std::string_view castingId, golarion::RepertoireSelectionDefinition selection);
        void removeSpellFromRepertoire(std::string_view castingId, std::string_view spellId);
        void removeRepertoireSelection(std::string_view castingId, golarion::RepertoireSelectionDefinition selection);
        void prepareSpell(std::string_view castingId, const std::vector<golarion::SpellSlotId> &slots, const golarion::SpellPreparationDefinition &definition);
        void prepareFlexibleSpell(std::string_view castingId, const golarion::SpellSlotId &preparation, const golarion::SpellPreparationDefinition &definition);
        std::optional<golarion::SpellCastResult> consumePreparedSpell(std::string_view castingId, const golarion::SpellSlotId &slot, const golarion::PreparedSpellConsumptionDefinition &definition = {});
        std::optional<golarion::SpellCastResult> castCantrip(std::string_view castingId, const golarion::SpontaneousSpellConsumptionDefinition &definition);
        std::optional<golarion::SpellCastResult> castFlexibleCantrip(std::string_view castingId, const golarion::FlexibleSpellConsumptionDefinition &definition);
        std::optional<golarion::SpellCastResult> consumeSpontaneousSpell(std::string_view castingId, const golarion::SpellSlotId &slot, const golarion::SpontaneousSpellConsumptionDefinition &definition);
        std::optional<golarion::SpellCastResult> consumeFlexibleSpell(std::string_view castingId, const golarion::SpellSlotId &slot, const golarion::FlexibleSpellConsumptionDefinition &definition);
        void clearSpellSlot(std::string_view castingId, const golarion::SpellSlotId &slot);
        void clearFlexiblePreparation(std::string_view castingId, const golarion::SpellSlotId &preparation);
        void resetSpellSlots(std::string_view castingId);
        void refillGrantedSpell(std::string_view id);
        std::optional<golarion::SpellCastResult> consumeGrantedSpell(std::string_view id);
        void refillItemUsagePool(std::string_view itemId, std::string_view poolId);
        void restoreItemUsagePool(std::string_view itemId, std::string_view poolId, int amount);
        void selectAlternateRacialFeature(std::string_view featureId);
        void removeAlternateRacialFeature(std::string_view featureId);
        void setRacialChoice(std::string_view elementId, std::string_view choiceId, std::vector<std::string> optionIds);
        void setAbilityBaseValue(golarion::AbilityType type, int baseValue);
        void heal(int amount);
        void addTemporaryHitPoints(std::string source, int amount);
        void removeTemporaryHitPoints(std::string_view source);
        void damage(int amount, golarion::DamageLethality lethality);
        void setSkillRanks(golarion::SkillType type, int ranks);
        void addCustomClassSkill(golarion::SkillType type, std::optional<std::string> specializationId = std::nullopt);
        void removeCustomClassSkill(golarion::SkillType type, std::optional<std::string> specializationId = std::nullopt);
        void addSkillSpecialization(golarion::SkillType type, const golarion::SkillSpecializationDefinition &definition);
        void removeSkillSpecialization(golarion::SkillType type, const std::string &specializationId);
        void setSkillSpecializationRanks(golarion::SkillType type, const std::string &specializationId, int ranks);
        void createAttack(const golarion::AttackDefinition &definition);
        void removeAttack(std::string_view attackId);
        void renameAttack(std::string_view attackId, std::string_view name);
        void reorderAttack(std::string_view attackId, std::optional<std::string_view> beforeAttackId = std::nullopt);
        void assignStrikeToAttack(std::string_view attackId, std::string_view slotId, std::string_view strikeGrantId);
        void addCondition(golarion::ConditionEntryDefinition entry);
        void removeCondition(std::string_view entryId);
        void addMoney(golarion::CoinDenomination denomination, int quantity, std::string_view containerId);
        void addContainer(golarion::ContainerDefinition definition);
        void addCustomItemDefinition(golarion::ItemDefinition definition);
        void addItem(golarion::ItemInstanceDefinition definition, std::optional<std::string> containerId = std::nullopt);
        void equipItem(std::string_view itemId);
        void unequipItem(std::string_view itemId, std::optional<std::string> containerId = std::nullopt);
        void moveItem(std::string_view itemId, std::optional<std::string> containerId = std::nullopt);
        void reorderItem(std::string_view itemId, std::optional<std::string_view> beforeItemId = std::nullopt);
        void removeItem(std::string_view itemId);
        void setItemQuantity(std::string_view itemId, int quantity);
        void removeMoney(golarion::CoinDenomination denomination, int quantity, std::string_view containerId);
    };
}
