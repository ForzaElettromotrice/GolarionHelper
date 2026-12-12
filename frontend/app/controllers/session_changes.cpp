#include "session_changes.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/equipment/item_definition_json.hpp"

#include "golarion/persistence/character_image_json.hpp"
namespace sheet_ui
{
    using namespace golarion;
    using Json = nlohmann::json;
    namespace
    {
        const char *wire(Alignment value)
        {
            switch (value)
            {
            case Alignment::LawfulGood: return "lawfulGood";
            case Alignment::NeutralGood: return "neutralGood";
            case Alignment::ChaoticGood: return "chaoticGood";
            case Alignment::LawfulNeutral: return "lawfulNeutral";
            case Alignment::Neutral: return "neutral";
            case Alignment::ChaoticNeutral: return "chaoticNeutral";
            case Alignment::LawfulEvil: return "lawfulEvil";
            case Alignment::NeutralEvil: return "neutralEvil";
            case Alignment::ChaoticEvil: return "chaoticEvil";
            }
            throw std::invalid_argument("Unknown Alignment");
        }
        const char *wire(DamageLethality value)
        {
            switch (value)
            {
            case DamageLethality::Lethal: return "lethal";
            case DamageLethality::NonLethal: return "nonLethal";
            }
            throw std::invalid_argument("Unknown DamageLethality");
        }
        const char *wire(CoinDenomination value)
        {
            switch (value)
            {
            case CoinDenomination::Copper: return "copper";
            case CoinDenomination::Silver: return "silver";
            case CoinDenomination::Gold: return "gold";
            case CoinDenomination::Platinum: return "platinum";
            }
            throw std::invalid_argument("Unknown CoinDenomination");
        }
        const char *wire(LanguageOrigin value)
        {
            switch (value)
            {
            case LanguageOrigin::Intelligence: return "intelligence";
            case LanguageOrigin::Linguistics: return "linguistics";
            case LanguageOrigin::Extra: return "extra";
            case LanguageOrigin::CustomLinguistics: return "customLinguistics";
            }
            throw std::invalid_argument("Unknown LanguageOrigin");
        }
        const char *wire(MetamagicType value)
        {
            switch (value)
            {
            case MetamagicType::Empower: return "empower";
            case MetamagicType::Enlarge: return "enlarge";
            case MetamagicType::Extend: return "extend";
            case MetamagicType::Heighten: return "heighten";
            case MetamagicType::Maximize: return "maximize";
            case MetamagicType::Quicken: return "quicken";
            case MetamagicType::Silent: return "silent";
            case MetamagicType::Still: return "still";
            case MetamagicType::Widen: return "widen";
            case MetamagicType::Elemental: return "elemental";
            case MetamagicType::Reach: return "reach";
            case MetamagicType::Intensified: return "intensified";
            case MetamagicType::Selective: return "selective";
            }
            throw std::invalid_argument("Unknown MetamagicType");
        }
        const char *wire(ElementalDamageMode value)
        {
            switch (value)
            {
            case ElementalDamageMode::Replace: return "replace";
            case ElementalDamageMode::Split: return "split";
            }
            throw std::invalid_argument("Unknown ElementalDamageMode");
        }
        const char *wire(DamageType value)
        {
            switch (value)
            {
            case DamageType::Bludgeoning: return "bludgeoning";
            case DamageType::Piercing: return "piercing";
            case DamageType::Slashing: return "slashing";
            case DamageType::Acid: return "acid";
            case DamageType::Cold: return "cold";
            case DamageType::Electricity: return "electricity";
            case DamageType::Fire: return "fire";
            case DamageType::Sonic: return "sonic";
            case DamageType::Force: return "force";
            case DamageType::PositiveEnergy: return "positiveEnergy";
            case DamageType::NegativeEnergy: return "negativeEnergy";
            case DamageType::Untyped: return "untyped";
            }
            throw std::invalid_argument("Unknown DamageType");
        }
        const char *wire(EnhancementOriginType value)
        {
            switch (value)
            {
            case EnhancementOriginType::Custom: return "custom";
            case EnhancementOriginType::Spell: return "spell";
            case EnhancementOriginType::Item: return "item";
            case EnhancementOriginType::Ability: return "ability";
            }
            throw std::invalid_argument("Unknown EnhancementOriginType");
        }
        std::string_view wire(AbilityType v) { return resourceName(v); }
        std::string_view wire(SkillType v) { return resourceName(v); }
        std::string_view wire(CharacterClassType v) { return characterClassId(v); }
        Json wire(const EffectDefinition &v) { return effectDefinitionToJson(v); }
        Json wire(const ItemDefinition &v) { return itemDefinitionToJson(v); }
        template<class T> Json wire(const T &v) requires (!std::is_enum_v<T> && std::is_constructible_v<Json, T>) { return Json(v); }
        template<class T> Json wire(const std::optional<T> &v) { return v ? Json(wire(*v)) : Json(nullptr); }
        Json wire(const MetamagicApplication &v)
        {
            Json result{{"type", wire(v.type)}, {"grantId", v.grantId}};
            if (const auto *o = std::get_if<HeightenMetamagicOptions>(&v.options)) result["options"] = {{"effectiveSpellLevel", o->effectiveSpellLevel}};
            if (const auto *o = std::get_if<ReachMetamagicOptions>(&v.options)) result["options"] = {{"rangeSteps", o->rangeSteps}};
            if (const auto *o = std::get_if<ElementalMetamagicOptions>(&v.options)) result["options"] = {{"energy", wire(o->energy)}, {"mode", wire(o->mode)}};
            return result;
        }
        Json wire(const SpellSlotId &v) { return {{"groupId", wire(v.groupId)}, {"spellLevel", wire(v.spellLevel)}, {"index", wire(v.index)}}; }
        Json wire(const ItemChoiceSelection &v) { return {{"choiceId", wire(v.choiceId)}, {"optionIds", wire(v.optionIds)}}; }
        template<class Range> Json array(const Range &values)
        {
            Json result = Json::array();
            for (const auto &v : values) result.push_back(wire(v));
            return result;
        }
        template<class T> Json wire(const std::vector<T> &v) { return array(v); }
        template<class T> Json wire(const std::set<T> &v) { return array(v); }
        Json wire(const ClassOptionDefinition &v) { return {{"acquisitionId", wire(v.acquisitionId)}, {"choiceId", wire(v.choiceId)}, {"optionId", wire(v.optionId)}}; }
        Json wire(const AttackDefinition &v) { return {{"id", wire(v.id)}, {"name", wire(v.name)}, {"routineId", wire(v.routineId)}}; }
        Json wire(const SkillSpecializationDefinition &v) { return {{"id", wire(v.id)}, {"name", wire(v.name)}}; }
        Json wire(const ConditionEntryDefinition &v) { return {{"id", wire(v.id)}, {"conditionId", wire(v.conditionId)}, {"source", wire(v.source)}, {"severity", wire(v.severity)}, {"contributesToEscalation", wire(v.contributesToEscalation)}, {"stackingGroup", wire(v.stackingGroup)}, {"parameter", wire(v.parameter)}}; }
        Json wire(const RepertoireSelectionDefinition &v) { return {{"quotaId", wire(v.quotaId)}, {"spellLevel", wire(v.spellLevel)}, {"spellId", wire(v.spellId)}}; }
        Json wire(const SpellPreparationDefinition &v) { return {{"spellId", wire(v.spellId)}, {"metamagic", wire(v.metamagic)}}; }
        Json wire(const PreparedSpellConsumptionDefinition &v) { return {{"replacementSpellId", wire(v.replacementSpellId)}, {"metamagic", wire(v.metamagic)}}; }
        Json wire(const SpontaneousSpellConsumptionDefinition &v) { return {{"spellId", wire(v.spellId)}, {"metamagic", wire(v.metamagic)}}; }
        Json wire(const FlexibleSpellConsumptionDefinition &v) { return {{"preparation", wire(v.preparation)}, {"metamagic", wire(v.metamagic)}, {"mixingPermissionId", wire(v.mixingPermissionId)}}; }
        Json wire(const ItemInstanceDefinition &v) { return {{"id", wire(v.id)}, {"itemDefinitionId", wire(v.itemDefinitionId)}, {"quantity", wire(v.quantity)}, {"choices", wire(v.choices)}, {"remainingUses", wire(v.remainingUses)}}; }
        Json wire(const EnhancementOrigin &v) { return {{"type", wire(v.type)}, {"definitionId", wire(v.definitionId)}, {"sourceSheetId", wire(v.sourceSheetId)}}; }
        Json wire(const EnhancementGroupDefinition &v)
        {
            return {{"id", v.id}, {"name", v.name}, {"active", v.active}, {"enhancements", array(v.enhancements)},
                {"description", wire(v.description)}, {"origin", v.origin ? wire(*v.origin) : Json(nullptr)}};
        }
        Json wire(const ContainerDefinition &v)
        {
            // The desktop form creates virtual containers without selectors or quantity limits.
            if (v.acceptedItems || !v.quantityLimits.empty()) throw std::invalid_argument("Unsupported container filter");
            return {{"id", v.id}, {"name", v.name}, {"ownerItemId", wire(v.ownerItemId)},
                {"maximumContentsVolumeMilliliters", wire(v.maximumContentsVolumeMilliliters)}, {"maximumContentsWeightGrams", wire(v.maximumContentsWeightGrams)},
                {"ignoresContentsWeight", v.ignoresContentsWeight}, {"ignoresContentsVolume", v.ignoresContentsVolume},
                {"contributesToCarriedWeight", v.contributesToCarriedWeight}, {"allowsPossessionEffects", v.allowsPossessionEffects}};
        }
    }
    void SessionChanges::addClassLevel(CharacterClassType type, std::optional<int> hitDieResult)
    {
        actions.push_back({{"method", "addClassLevel"}, {"args", {{"type", wire(type)}, {"hitDieResult", wire(hitDieResult)}}}});
    }
    void SessionChanges::removeClassLevel(CharacterClassType type)
    {
        actions.push_back({{"method", "removeClassLevel"}, {"args", {{"type", wire(type)}}}});
    }
    void SessionChanges::setClassHitDieResult(CharacterClassType type, int classLevel, int result)
    {
        actions.push_back({{"method", "setClassHitDieResult"}, {"args", {{"type", wire(type)}, {"classLevel", wire(classLevel)}, {"result", wire(result)}}}});
    }
    void SessionChanges::setFavoredClasses(std::set<CharacterClassType> types)
    {
        actions.push_back({{"method", "setFavoredClasses"}, {"args", {{"types", wire(types)}}}});
    }
    void SessionChanges::selectFavoredClassBonus(CharacterClassType type, int classLevel, std::string optionId)
    {
        actions.push_back({{"method", "selectFavoredClassBonus"}, {"args", {{"type", wire(type)}, {"classLevel", wire(classLevel)}, {"optionId", wire(optionId)}}}});
    }
    void SessionChanges::addClassArchetype(CharacterClassType type, const std::string &archetypeId)
    {
        actions.push_back({{"method", "addClassArchetype"}, {"args", {{"type", wire(type)}, {"archetypeId", wire(archetypeId)}}}});
    }
    void SessionChanges::removeClassArchetype(CharacterClassType type, const std::string &archetypeId)
    {
        actions.push_back({{"method", "removeClassArchetype"}, {"args", {{"type", wire(type)}, {"archetypeId", wire(archetypeId)}}}});
    }
    void SessionChanges::addEnhancementGroup(EnhancementGroupDefinition data)
    {
        actions.push_back({{"method", "addEnhancementGroup"}, {"args", {{"data", wire(data)}}}});
    }
    void SessionChanges::removeEnhancementGroup(std::string_view groupId)
    {
        actions.push_back({{"method", "removeEnhancementGroup"}, {"args", {{"groupId", wire(groupId)}}}});
    }
    void SessionChanges::addEnhancement(std::string_view groupId, EffectDefinition data)
    {
        actions.push_back({{"method", "addEnhancement"}, {"args", {{"groupId", wire(groupId)}, {"data", wire(data)}}}});
    }
    void SessionChanges::removeEnhancement(std::string_view groupId, std::string_view id)
    {
        actions.push_back({{"method", "removeEnhancement"}, {"args", {{"groupId", wire(groupId)}, {"id", wire(id)}}}});
    }
    void SessionChanges::setEnhancementGroupActive(std::string_view groupId, bool active)
    {
        actions.push_back({{"method", "setEnhancementGroupActive"}, {"args", {{"groupId", wire(groupId)}, {"active", wire(active)}}}});
    }
    void SessionChanges::selectClassOption(CharacterClassType type, const ClassOptionDefinition &definition)
    {
        actions.push_back({{"method", "selectClassOption"}, {"args", {{"type", wire(type)}, {"definition", wire(definition)}}}});
    }
    void SessionChanges::unselectClassOption(CharacterClassType type, const ClassOptionDefinition &definition)
    {
        actions.push_back({{"method", "unselectClassOption"}, {"args", {{"type", wire(type)}, {"definition", wire(definition)}}}});
    }
    void SessionChanges::setPortrait(CharacterImage image) { actions.push_back({{"method","setPortrait"},{"args",{{"image",persistence::imageToJson(std::move(image))}}}}); }
    void SessionChanges::setToken(CharacterImage image) { actions.push_back({{"method","setToken"},{"args",{{"image",persistence::imageToJson(std::move(image))}}}}); }
    void SessionChanges::clearPortrait() { actions.push_back({{"method","clearPortrait"},{"args",Json::object()}}); }
    void SessionChanges::clearToken() { actions.push_back({{"method","clearToken"},{"args",Json::object()}}); }

    void SessionChanges::setNotes(std::string notes)
    {
        actions.push_back({{"method", "setNotes"}, {"args", {{"notes", wire(notes)}}}});
    }
    void SessionChanges::setName(std::string_view name)
    {
        actions.push_back({{"method", "setName"}, {"args", {{"name", wire(name)}}}});
    }
    void SessionChanges::setPlayerName(std::string_view playerName)
    {
        actions.push_back({{"method", "setPlayerName"}, {"args", {{"playerName", wire(playerName)}}}});
    }
    void SessionChanges::setAlignment(std::optional<Alignment> alignment)
    {
        actions.push_back({{"method", "setAlignment"}, {"args", {{"alignment", wire(alignment)}}}});
    }
    void SessionChanges::setHomeland(std::optional<std::string> homeland)
    {
        actions.push_back({{"method", "setHomeland"}, {"args", {{"homeland", wire(homeland)}}}});
    }
    void SessionChanges::setGender(std::optional<std::string> gender)
    {
        actions.push_back({{"method", "setGender"}, {"args", {{"gender", wire(gender)}}}});
    }
    void SessionChanges::setAge(std::optional<int> age)
    {
        actions.push_back({{"method", "setAge"}, {"args", {{"age", wire(age)}}}});
    }
    void SessionChanges::setHeightCentimeters(std::optional<int> heightCentimeters)
    {
        actions.push_back({{"method", "setHeightCentimeters"}, {"args", {{"heightCentimeters", wire(heightCentimeters)}}}});
    }
    void SessionChanges::setWeightGrams(std::optional<std::int64_t> weightGrams)
    {
        actions.push_back({{"method", "setWeightGrams"}, {"args", {{"weightGrams", wire(weightGrams)}}}});
    }
    void SessionChanges::setHair(std::optional<std::string> hair)
    {
        actions.push_back({{"method", "setHair"}, {"args", {{"hair", wire(hair)}}}});
    }
    void SessionChanges::setEyes(std::optional<std::string> eyes)
    {
        actions.push_back({{"method", "setEyes"}, {"args", {{"eyes", wire(eyes)}}}});
    }
    void SessionChanges::setAppearance(std::optional<std::string> appearance)
    {
        actions.push_back({{"method", "setAppearance"}, {"args", {{"appearance", wire(appearance)}}}});
    }
    void SessionChanges::setRace(std::string_view raceDefinitionId)
    {
        actions.push_back({{"method", "setRace"}, {"args", {{"raceDefinitionId", wire(raceDefinitionId)}}}});
    }
    void SessionChanges::addExtraFeatSlot(std::string_view slotId)
    {
        actions.push_back({{"method", "addExtraFeatSlot"}, {"args", {{"slotId", wire(slotId)}}}});
    }
    void SessionChanges::removeExtraFeatSlot(std::string_view slotId)
    {
        actions.push_back({{"method", "removeExtraFeatSlot"}, {"args", {{"slotId", wire(slotId)}}}});
    }
    void SessionChanges::selectFeat(std::string_view slotId, std::string_view featId, FeatChoices choices)
    {
        actions.push_back({{"method", "selectFeat"}, {"args", {{"slotId", wire(slotId)}, {"featId", wire(featId)}, {"choices", wire(choices)}}}});
    }
    void SessionChanges::removeFeat(std::string_view slotId)
    {
        actions.push_back({{"method", "removeFeat"}, {"args", {{"slotId", wire(slotId)}}}});
    }
    void SessionChanges::addLanguage(std::string_view languageId, LanguageOrigin origin)
    {
        actions.push_back({{"method", "addLanguage"}, {"args", {{"languageId", wire(languageId)}, {"origin", wire(origin)}}}});
    }
    void SessionChanges::removeLanguage(std::string_view languageId)
    {
        actions.push_back({{"method", "removeLanguage"}, {"args", {{"languageId", wire(languageId)}}}});
    }
    void SessionChanges::addSpellToRepertoire(std::string_view castingId, std::string_view spellId)
    {
        actions.push_back({{"method", "addSpellToRepertoire"}, {"args", {{"castingId", wire(castingId)}, {"spellId", wire(spellId)}}}});
    }
    void SessionChanges::selectRepertoireSpell(std::string_view castingId, RepertoireSelectionDefinition selection)
    {
        actions.push_back({{"method", "selectRepertoireSpell"}, {"args", {{"castingId", wire(castingId)}, {"selection", wire(selection)}}}});
    }
    void SessionChanges::removeSpellFromRepertoire(std::string_view castingId, std::string_view spellId)
    {
        actions.push_back({{"method", "removeSpellFromRepertoire"}, {"args", {{"castingId", wire(castingId)}, {"spellId", wire(spellId)}}}});
    }
    void SessionChanges::removeRepertoireSelection(std::string_view castingId, RepertoireSelectionDefinition selection)
    {
        actions.push_back({{"method", "removeRepertoireSelection"}, {"args", {{"castingId", wire(castingId)}, {"selection", wire(selection)}}}});
    }
    void SessionChanges::prepareSpell(std::string_view castingId, const std::vector<SpellSlotId> &slots, const SpellPreparationDefinition &definition)
    {
        actions.push_back({{"method", "prepareSpell"}, {"args", {{"castingId", wire(castingId)}, {"slots", wire(slots)}, {"definition", wire(definition)}}}});
    }
    void SessionChanges::prepareFlexibleSpell(std::string_view castingId, const SpellSlotId &preparation, const SpellPreparationDefinition &definition)
    {
        actions.push_back({{"method", "prepareFlexibleSpell"}, {"args", {{"castingId", wire(castingId)}, {"preparation", wire(preparation)}, {"definition", wire(definition)}}}});
    }
    std::optional<golarion::SpellCastResult> SessionChanges::consumePreparedSpell(std::string_view castingId, const SpellSlotId &slot, const PreparedSpellConsumptionDefinition &definition)
    {
        actions.push_back({{"method", "consumePreparedSpell"}, {"args", {{"castingId", wire(castingId)}, {"slot", wire(slot)}, {"definition", wire(definition)}}}});
        return std::nullopt;
    }
    std::optional<golarion::SpellCastResult> SessionChanges::castCantrip(std::string_view castingId, const SpontaneousSpellConsumptionDefinition &definition)
    {
        actions.push_back({{"method", "castCantrip"}, {"args", {{"castingId", wire(castingId)}, {"definition", wire(definition)}}}});
        return std::nullopt;
    }
    std::optional<golarion::SpellCastResult> SessionChanges::castFlexibleCantrip(std::string_view castingId, const FlexibleSpellConsumptionDefinition &definition)
    {
        actions.push_back({{"method", "castFlexibleCantrip"}, {"args", {{"castingId", wire(castingId)}, {"definition", wire(definition)}}}});
        return std::nullopt;
    }
    std::optional<golarion::SpellCastResult> SessionChanges::consumeSpontaneousSpell(std::string_view castingId, const SpellSlotId &slot, const SpontaneousSpellConsumptionDefinition &definition)
    {
        actions.push_back({{"method", "consumeSpontaneousSpell"}, {"args", {{"castingId", wire(castingId)}, {"slot", wire(slot)}, {"definition", wire(definition)}}}});
        return std::nullopt;
    }
    std::optional<golarion::SpellCastResult> SessionChanges::consumeFlexibleSpell(std::string_view castingId, const SpellSlotId &slot, const FlexibleSpellConsumptionDefinition &definition)
    {
        actions.push_back({{"method", "consumeFlexibleSpell"}, {"args", {{"castingId", wire(castingId)}, {"slot", wire(slot)}, {"definition", wire(definition)}}}});
        return std::nullopt;
    }
    void SessionChanges::clearSpellSlot(std::string_view castingId, const SpellSlotId &slot)
    {
        actions.push_back({{"method", "clearSpellSlot"}, {"args", {{"castingId", wire(castingId)}, {"slot", wire(slot)}}}});
    }
    void SessionChanges::clearFlexiblePreparation(std::string_view castingId, const SpellSlotId &preparation)
    {
        actions.push_back({{"method", "clearFlexiblePreparation"}, {"args", {{"castingId", wire(castingId)}, {"preparation", wire(preparation)}}}});
    }
    void SessionChanges::resetSpellSlots(std::string_view castingId)
    {
        actions.push_back({{"method", "resetSpellSlots"}, {"args", {{"castingId", wire(castingId)}}}});
    }
    std::optional<golarion::SpellCastResult> SessionChanges::consumeGrantedSpell(std::string_view id)
    {
        actions.push_back({{"method", "consumeGrantedSpell"}, {"args", {{"id", wire(id)}}}});
        return std::nullopt;
    }
    void SessionChanges::refillGrantedSpell(std::string_view id)
    {
        actions.push_back({{"method", "refillGrantedSpell"}, {"args", {{"id", wire(id)}}}});
    }
    void SessionChanges::refillItemUsagePool(std::string_view itemId, std::string_view poolId)
    {
        actions.push_back({{"method", "refillItemUsagePool"}, {"args", {{"itemId", wire(itemId)}, {"poolId", wire(poolId)}}}});
    }
    void SessionChanges::restoreItemUsagePool(std::string_view itemId, std::string_view poolId, int amount)
    {
        actions.push_back({{"method", "restoreItemUsagePool"}, {"args", {{"itemId", wire(itemId)}, {"poolId", wire(poolId)}, {"amount", wire(amount)}}}});
    }
    void SessionChanges::selectAlternateRacialFeature(std::string_view featureId)
    {
        actions.push_back({{"method", "selectAlternateRacialFeature"}, {"args", {{"featureId", wire(featureId)}}}});
    }
    void SessionChanges::removeAlternateRacialFeature(std::string_view featureId)
    {
        actions.push_back({{"method", "removeAlternateRacialFeature"}, {"args", {{"featureId", wire(featureId)}}}});
    }
    void SessionChanges::setRacialChoice(std::string_view elementId, std::string_view choiceId, std::vector<std::string> optionIds)
    {
        actions.push_back({{"method", "setRacialChoice"}, {"args", {{"elementId", wire(elementId)}, {"choiceId", wire(choiceId)}, {"optionIds", wire(optionIds)}}}});
    }
    void SessionChanges::setAbilityBaseValue(AbilityType type, int baseValue)
    {
        actions.push_back({{"method", "setAbilityBaseValue"}, {"args", {{"type", wire(type)}, {"baseValue", wire(baseValue)}}}});
    }
    void SessionChanges::heal(int amount)
    {
        actions.push_back({{"method", "heal"}, {"args", {{"amount", wire(amount)}}}});
    }
    void SessionChanges::addTemporaryHitPoints(std::string source, int amount)
    {
        actions.push_back({{"method", "addTemporaryHitPoints"}, {"args", {{"source", wire(source)}, {"amount", wire(amount)}}}});
    }
    void SessionChanges::removeTemporaryHitPoints(std::string_view source)
    {
        actions.push_back({{"method", "removeTemporaryHitPoints"}, {"args", {{"source", wire(source)}}}});
    }
    void SessionChanges::damage(int amount, DamageLethality lethality)
    {
        actions.push_back({{"method", "damage"}, {"args", {{"amount", wire(amount)}, {"lethality", wire(lethality)}}}});
    }
    void SessionChanges::setSkillRanks(SkillType type, int ranks)
    {
        actions.push_back({{"method", "setSkillRanks"}, {"args", {{"type", wire(type)}, {"ranks", wire(ranks)}}}});
    }
    void SessionChanges::addCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        actions.push_back({{"method", "addCustomClassSkill"}, {"args", {{"type", wire(type)}, {"specializationId", wire(specializationId)}}}});
    }
    void SessionChanges::removeCustomClassSkill(SkillType type, std::optional<std::string> specializationId)
    {
        actions.push_back({{"method", "removeCustomClassSkill"}, {"args", {{"type", wire(type)}, {"specializationId", wire(specializationId)}}}});
    }
    void SessionChanges::addSkillSpecialization(SkillType type, const SkillSpecializationDefinition &definition)
    {
        actions.push_back({{"method", "addSkillSpecialization"}, {"args", {{"type", wire(type)}, {"definition", wire(definition)}}}});
    }
    void SessionChanges::removeSkillSpecialization(SkillType type, const std::string &specializationId)
    {
        actions.push_back({{"method", "removeSkillSpecialization"}, {"args", {{"type", wire(type)}, {"specializationId", wire(specializationId)}}}});
    }
    void SessionChanges::setSkillSpecializationRanks(SkillType type, const std::string &specializationId, int ranks)
    {
        actions.push_back({{"method", "setSkillSpecializationRanks"}, {"args", {{"type", wire(type)}, {"specializationId", wire(specializationId)}, {"ranks", wire(ranks)}}}});
    }
    void SessionChanges::createAttack(const AttackDefinition &definition)
    {
        actions.push_back({{"method", "createAttack"}, {"args", {{"definition", wire(definition)}}}});
    }
    void SessionChanges::removeAttack(std::string_view attackId)
    {
        actions.push_back({{"method", "removeAttack"}, {"args", {{"attackId", wire(attackId)}}}});
    }
    void SessionChanges::renameAttack(std::string_view attackId, std::string_view name)
    {
        actions.push_back({{"method", "renameAttack"}, {"args", {{"attackId", wire(attackId)}, {"name", wire(name)}}}});
    }
    void SessionChanges::reorderAttack(std::string_view attackId, std::optional<std::string_view> beforeAttackId)
    {
        actions.push_back({{"method", "reorderAttack"}, {"args", {{"attackId", wire(attackId)}, {"beforeAttackId", wire(beforeAttackId)}}}});
    }
    void SessionChanges::assignStrikeToAttack(std::string_view attackId, std::string_view slotId, std::string_view strikeGrantId)
    {
        actions.push_back({{"method", "assignStrikeToAttack"}, {"args", {{"attackId", wire(attackId)}, {"slotId", wire(slotId)}, {"strikeGrantId", wire(strikeGrantId)}}}});
    }
    void SessionChanges::addCondition(ConditionEntryDefinition entry)
    {
        actions.push_back({{"method", "addCondition"}, {"args", {{"entry", wire(entry)}}}});
    }
    void SessionChanges::removeCondition(std::string_view entryId)
    {
        actions.push_back({{"method", "removeCondition"}, {"args", {{"entryId", wire(entryId)}}}});
    }
    void SessionChanges::addMoney(CoinDenomination denomination, int quantity, std::string_view containerId)
    {
        actions.push_back({{"method", "addMoney"}, {"args", {{"denomination", wire(denomination)}, {"quantity", wire(quantity)}, {"containerId", wire(containerId)}}}});
    }
    void SessionChanges::addContainer(ContainerDefinition definition)
    {
        actions.push_back({{"method", "addContainer"}, {"args", {{"definition", wire(definition)}}}});
    }
    void SessionChanges::addCustomItemDefinition(ItemDefinition definition)
    {
        actions.push_back({{"method", "addCustomItemDefinition"}, {"args", {{"definition", wire(definition)}}}});
    }
    void SessionChanges::addItem(ItemInstanceDefinition definition, std::optional<std::string> containerId)
    {
        actions.push_back({{"method", "addItem"}, {"args", {{"definition", wire(definition)}, {"containerId", wire(containerId)}}}});
    }
    void SessionChanges::equipItem(std::string_view itemId)
    {
        actions.push_back({{"method", "equipItem"}, {"args", {{"itemId", wire(itemId)}}}});
    }
    void SessionChanges::unequipItem(std::string_view itemId, std::optional<std::string> containerId)
    {
        actions.push_back({{"method", "unequipItem"}, {"args", {{"itemId", wire(itemId)}, {"containerId", wire(containerId)}}}});
    }
    void SessionChanges::moveItem(std::string_view itemId, std::optional<std::string> containerId)
    {
        actions.push_back({{"method", "moveItem"}, {"args", {{"itemId", wire(itemId)}, {"containerId", wire(containerId)}}}});
    }
    void SessionChanges::reorderItem(std::string_view itemId, std::optional<std::string_view> beforeItemId)
    {
        actions.push_back({{"method", "reorderItem"}, {"args", {{"itemId", wire(itemId)}, {"beforeItemId", wire(beforeItemId)}}}});
    }
    void SessionChanges::removeItem(std::string_view itemId)
    {
        actions.push_back({{"method", "removeItem"}, {"args", {{"itemId", wire(itemId)}}}});
    }
    void SessionChanges::setItemQuantity(std::string_view itemId, int quantity)
    {
        actions.push_back({{"method", "setItemQuantity"}, {"args", {{"itemId", wire(itemId)}, {"quantity", wire(quantity)}}}});
    }
    void SessionChanges::removeMoney(CoinDenomination denomination, int quantity, std::string_view containerId)
    {
        actions.push_back({{"method", "removeMoney"}, {"args", {{"denomination", wire(denomination)}, {"quantity", wire(quantity)}, {"containerId", wire(containerId)}}}});
    }
}
