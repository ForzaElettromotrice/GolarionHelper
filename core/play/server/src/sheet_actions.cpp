#include "sheet_actions.hpp"
#include "protocol.hpp"
#include "golarion/character/character_sheet.hpp"
#include "golarion/character/feat_definition_json.hpp"
#include "golarion/character/spell_definition_json.hpp"
#include "golarion/character/spell_cast_result_json.hpp"
#include "golarion/effect/effect_json.hpp"
#include "golarion/equipment/item_definition_json.hpp"

#include <nlohmann/json.hpp>
#include <limits>
#include <set>
#include <type_traits>
#include <utility>
#include <variant>

#include "golarion/persistence/character_image_json.hpp"
namespace golarion::play::detail
{
    namespace
    {
        using Json = nlohmann::json;

        template<class T> T decode(const Json &value);

        struct Fields
        {
            const Json &json;
            mutable std::size_t used = 0;
            explicit Fields(const Json &value) : json(value)
            {
                if (!json.is_object()) throw std::invalid_argument("Expected an object");
            }
            template<class T> T get(const char *name) const
            {
                ++used;
                return decode<T>(json.at(name));
            }
            template<class T> T fallback(const char *name, T defaultValue = {}) const
            {
                return json.contains(name) ? get<T>(name) : std::move(defaultValue);
            }
            void finish() const
            {
                if (used != json.size()) throw std::invalid_argument("Unknown sheet action field");
            }
        };

        template<class T> struct Reader;
        template<> struct Reader<CharacterImage> {
            static CharacterImage read(const Json &value) {
                auto image = persistence::imageFromJson(value);
                if (!image) throw std::invalid_argument("Expected a character image");
                return std::move(*image);
            }
        };
        template<class T> T decode(const Json &v)
        {
            if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::string>) return v.get<T>();
            else if constexpr (std::is_integral_v<T>)
            {
                if (!v.is_number_integer()) throw std::invalid_argument("Expected an integer");
                if (v.is_number_unsigned())
                {
                    auto n = v.get<std::uint64_t>();
                    if (std::in_range<T>(n)) return static_cast<T>(n);
                }
                else if (auto n = v.get<std::int64_t>(); std::in_range<T>(n)) return static_cast<T>(n);
                throw std::invalid_argument("Integer outside supported range");
            }
            else return Reader<T>::read(v);
        }
        template<class T> struct Reader<std::optional<T>>
        {
            static std::optional<T> read(const Json &v) { return v.is_null() ? std::nullopt : std::optional<T>(decode<T>(v)); }
        };
        template<class T> struct Reader<std::vector<T>>
        {
            static std::vector<T> read(const Json &v)
            {
                std::vector<T> result;
                for (const auto &entry : v.get_ref<const Json::array_t &>()) result.push_back(decode<T>(entry));
                return result;
            }
        };
        template<class T> struct Reader<std::set<T>>
        {
            static std::set<T> read(const Json &v) { auto entries = decode<std::vector<T>>(v); return {entries.begin(), entries.end()}; }
        };
        template<class T> struct Reader<std::map<std::string,T>>
        {
            static std::map<std::string,T> read(const Json &v)
            {
                std::map<std::string,T> result;
                for (const auto &[key, entry] : v.get_ref<const Json::object_t &>()) result.emplace(key, decode<T>(entry));
                return result;
            }
        };
        template<> struct Reader<ItemDefinition>
        {
            static ItemDefinition read(const Json &v) { return itemDefinitionFromJson(v); }
        };
        template<> struct Reader<EffectDefinition>
        {
            static EffectDefinition read(const Json &v) { return effectDefinitionFromJson(v); }
        };
        template<> struct Reader<SpellDefinition>
        {
            static SpellDefinition read(const Json &v) { return spellDefinitionFromJson(v); }
        };
        template<> struct Reader<FeatDefinition>
        {
            static FeatDefinition read(const Json &v) { return featDefinitionFromJson(v); }
        };
        template<> struct Reader<CharacterClassType>
        {
            static CharacterClassType read(const Json &v) { return characterClassFromId(v.get<std::string>()); }
        };
        template<> struct Reader<SkillType>
        {
            static SkillType read(const Json &v) { const auto &id = v.get_ref<const std::string &>(); for (int i = 0; i <= static_cast<int>(SkillType::Fly); ++i) if (id == resourceName(static_cast<SkillType>(i))) return static_cast<SkillType>(i); throw std::invalid_argument("Unknown SkillType"); }
        };
        template<> struct Reader<AbilityType>
        {
            static AbilityType read(const Json &v) { const auto &id = v.get_ref<const std::string &>(); for (int i = 0; i <= static_cast<int>(AbilityType::Charisma); ++i) if (id == resourceName(static_cast<AbilityType>(i))) return static_cast<AbilityType>(i); throw std::invalid_argument("Unknown AbilityType"); }
        };
        template<> struct Reader<DamageLethality>
        {
            static DamageLethality read(const Json &v)
            {
                if (v == "lethal") return DamageLethality::Lethal;
                if (v == "nonLethal") return DamageLethality::NonLethal;
                throw std::invalid_argument("Unknown DamageLethality");
            }
        };
        template<> struct Reader<Alignment>
        {
            static Alignment read(const Json &v)
            {
                if (v == "lawfulGood") return Alignment::LawfulGood;
                if (v == "neutralGood") return Alignment::NeutralGood;
                if (v == "chaoticGood") return Alignment::ChaoticGood;
                if (v == "lawfulNeutral") return Alignment::LawfulNeutral;
                if (v == "neutral") return Alignment::Neutral;
                if (v == "chaoticNeutral") return Alignment::ChaoticNeutral;
                if (v == "lawfulEvil") return Alignment::LawfulEvil;
                if (v == "neutralEvil") return Alignment::NeutralEvil;
                if (v == "chaoticEvil") return Alignment::ChaoticEvil;
                throw std::invalid_argument("Unknown Alignment");
            }
        };
        template<> struct Reader<CoinDenomination>
        {
            static CoinDenomination read(const Json &v)
            {
                if (v == "copper") return CoinDenomination::Copper;
                if (v == "silver") return CoinDenomination::Silver;
                if (v == "gold") return CoinDenomination::Gold;
                if (v == "platinum") return CoinDenomination::Platinum;
                throw std::invalid_argument("Unknown CoinDenomination");
            }
        };
        template<> struct Reader<LanguageOrigin>
        {
            static LanguageOrigin read(const Json &v)
            {
                if (v == "intelligence") return LanguageOrigin::Intelligence;
                if (v == "linguistics") return LanguageOrigin::Linguistics;
                if (v == "extra") return LanguageOrigin::Extra;
                if (v == "customLinguistics") return LanguageOrigin::CustomLinguistics;
                throw std::invalid_argument("Unknown LanguageOrigin");
            }
        };
        template<> struct Reader<EnhancementOriginType>
        {
            static EnhancementOriginType read(const Json &v)
            {
                if (v == "custom") return EnhancementOriginType::Custom;
                if (v == "spell") return EnhancementOriginType::Spell;
                if (v == "item") return EnhancementOriginType::Item;
                if (v == "ability") return EnhancementOriginType::Ability;
                throw std::invalid_argument("Unknown EnhancementOriginType");
            }
        };
        template<> struct Reader<MetamagicType>
        {
            static MetamagicType read(const Json &v)
            {
                if (v == "empower") return MetamagicType::Empower;
                if (v == "enlarge") return MetamagicType::Enlarge;
                if (v == "extend") return MetamagicType::Extend;
                if (v == "heighten") return MetamagicType::Heighten;
                if (v == "maximize") return MetamagicType::Maximize;
                if (v == "quicken") return MetamagicType::Quicken;
                if (v == "silent") return MetamagicType::Silent;
                if (v == "still") return MetamagicType::Still;
                if (v == "widen") return MetamagicType::Widen;
                if (v == "elemental") return MetamagicType::Elemental;
                if (v == "reach") return MetamagicType::Reach;
                if (v == "intensified") return MetamagicType::Intensified;
                if (v == "selective") return MetamagicType::Selective;
                throw std::invalid_argument("Unknown MetamagicType");
            }
        };
        template<> struct Reader<ElementalDamageMode>
        {
            static ElementalDamageMode read(const Json &v)
            {
                if (v == "replace") return ElementalDamageMode::Replace;
                if (v == "split") return ElementalDamageMode::Split;
                throw std::invalid_argument("Unknown ElementalDamageMode");
            }
        };
        template<> struct Reader<DamageType>
        {
            static DamageType read(const Json &v)
            {
                if (v == "acid") return DamageType::Acid;
                if (v == "cold") return DamageType::Cold;
                if (v == "electricity") return DamageType::Electricity;
                if (v == "fire") return DamageType::Fire;
                if (v == "sonic") return DamageType::Sonic;
                if (v == "force") return DamageType::Force;
                if (v == "positiveEnergy") return DamageType::PositiveEnergy;
                if (v == "negativeEnergy") return DamageType::NegativeEnergy;
                if (v == "bludgeoning") return DamageType::Bludgeoning;
                if (v == "piercing") return DamageType::Piercing;
                if (v == "slashing") return DamageType::Slashing;
                if (v == "untyped") return DamageType::Untyped;
                throw std::invalid_argument("Unknown DamageType");
            }
        };
        template<> struct Reader<AttackDefinition>
        {
            static AttackDefinition read(const Json &v)
            {
                Fields f(v);
                AttackDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("name"),
                    f.get<std::string>("routineId")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ClassOptionDefinition>
        {
            static ClassOptionDefinition read(const Json &v)
            {
                Fields f(v);
                ClassOptionDefinition result{
                    f.get<std::string>("acquisitionId"),
                    f.get<std::string>("choiceId"),
                    f.get<std::string>("optionId")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<SkillSpecializationDefinition>
        {
            static SkillSpecializationDefinition read(const Json &v)
            {
                Fields f(v);
                SkillSpecializationDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("name")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<RepertoireSelectionDefinition>
        {
            static RepertoireSelectionDefinition read(const Json &v)
            {
                Fields f(v);
                RepertoireSelectionDefinition result{
                    f.get<std::string>("quotaId"),
                    f.get<int>("spellLevel"),
                    f.get<std::string>("spellId")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<SpellSlotId>
        {
            static SpellSlotId read(const Json &v)
            {
                Fields f(v);
                SpellSlotId result{
                    f.get<std::string>("groupId"),
                    f.get<int>("spellLevel"),
                    f.get<std::size_t>("index")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ItemChoiceSelection>
        {
            static ItemChoiceSelection read(const Json &v)
            {
                Fields f(v);
                ItemChoiceSelection result{
                    f.get<std::string>("choiceId"),
                    f.get<std::vector<std::string>>("optionIds")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ItemSelectorDefinition>
        {
            static ItemSelectorDefinition read(const Json &v)
            {
                Fields f(v);
                ItemSelectorDefinition result{
                    f.fallback<std::vector<std::string>>("definitionIds"),
                    f.fallback<std::vector<std::string>>("tags")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ItemSelector>
        {
            static ItemSelector read(const Json &v) { return ItemSelector(decode<ItemSelectorDefinition>(v)); }
        };
        template<> struct Reader<ItemQuantityLimit>
        {
            static ItemQuantityLimit read(const Json &v)
            {
                Fields f(v);
                ItemQuantityLimit result{
                    f.get<std::int64_t>("maximumQuantity"),
                    f.fallback<std::optional<ItemSelector>>("selector")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ItemInstanceDefinition>
        {
            static ItemInstanceDefinition read(const Json &v)
            {
                Fields f(v);
                ItemInstanceDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("itemDefinitionId"),
                    f.fallback<int>("quantity", 1),
                    f.fallback<std::vector<ItemChoiceSelection>>("choices"),
                    f.fallback<std::optional<std::map<std::string,int>>>("remainingUses")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ContainerDefinition>
        {
            static ContainerDefinition read(const Json &v)
            {
                Fields f(v);
                ContainerDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("name"),
                    f.fallback<std::optional<std::string>>("ownerItemId"),
                    f.fallback<std::optional<std::int64_t>>("maximumContentsWeightGrams"),
                    f.fallback<std::optional<std::int64_t>>("maximumContentsVolumeMilliliters"),
                    f.fallback<std::optional<ItemSelector>>("acceptedItems"),
                    f.fallback<std::vector<ItemQuantityLimit>>("quantityLimits"),
                    f.fallback<bool>("ignoresContentsWeight"),
                    f.fallback<bool>("ignoresContentsVolume"),
                    f.fallback<bool>("allowsPossessionEffects", true),
                    f.fallback<bool>("contributesToCarriedWeight")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ConditionEntryDefinition>
        {
            static ConditionEntryDefinition read(const Json &v)
            {
                Fields f(v);
                ConditionEntryDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("conditionId"),
                    f.get<std::string>("source"),
                    f.fallback<int>("severity", 1),
                    f.fallback<bool>("contributesToEscalation", true),
                    f.fallback<std::optional<std::string>>("stackingGroup"),
                    f.fallback<std::optional<std::string>>("parameter")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ConditionEntry>
        {
            static ConditionEntry read(const Json &v) { return ConditionEntry(decode<ConditionEntryDefinition>(v)); }
        };
        template<> struct Reader<EnhancementOrigin>
        {
            static EnhancementOrigin read(const Json &v)
            {
                Fields f(v);
                EnhancementOrigin result{
                    f.fallback<EnhancementOriginType>("type"),
                    f.fallback<std::optional<std::string>>("definitionId"),
                    f.fallback<std::optional<std::string>>("sourceSheetId")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<EnhancementGroupDefinition>
        {
            static EnhancementGroupDefinition read(const Json &v)
            {
                Fields f(v);
                EnhancementGroupDefinition result{
                    f.get<std::string>("id"),
                    f.get<std::string>("name"),
                    f.fallback<std::vector<EffectDefinition>>("enhancements"),
                    f.fallback<bool>("active", true),
                    f.fallback<std::optional<std::string>>("description"),
                    f.fallback<std::optional<EnhancementOrigin>>("origin")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<HeightenMetamagicOptions>
        {
            static HeightenMetamagicOptions read(const Json &v)
            {
                Fields f(v);
                HeightenMetamagicOptions result{
                    f.get<int>("effectiveSpellLevel")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ReachMetamagicOptions>
        {
            static ReachMetamagicOptions read(const Json &v)
            {
                Fields f(v);
                ReachMetamagicOptions result{
                    f.get<int>("rangeSteps")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<ElementalMetamagicOptions>
        {
            static ElementalMetamagicOptions read(const Json &v)
            {
                Fields f(v);
                ElementalMetamagicOptions result{
                    f.get<DamageType>("energy"),
                    f.get<ElementalDamageMode>("mode")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<MetamagicApplication>
        {
            static MetamagicApplication read(const Json &v) { Fields f(v);
                MetamagicApplication result{f.get<MetamagicType>("type"), f.get<std::string>("grantId"), {}};
                if (v.contains("options"))
                {
                    if (result.type == MetamagicType::Heighten) result.options = f.get<HeightenMetamagicOptions>("options");
                    else if (result.type == MetamagicType::Reach) result.options = f.get<ReachMetamagicOptions>("options");
                    else if (result.type == MetamagicType::Elemental) result.options = f.get<ElementalMetamagicOptions>("options");
                }
                f.finish();
                return result; }
        };
        template<> struct Reader<SpellPreparationDefinition>
        {
            static SpellPreparationDefinition read(const Json &v)
            {
                Fields f(v);
                SpellPreparationDefinition result{
                    f.get<std::string>("spellId"),
                    f.fallback<std::vector<MetamagicApplication>>("metamagic")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<PreparedSpellConsumptionDefinition>
        {
            static PreparedSpellConsumptionDefinition read(const Json &v)
            {
                Fields f(v);
                PreparedSpellConsumptionDefinition result{
                    f.fallback<std::optional<std::string>>("replacementSpellId"),
                    f.fallback<std::vector<MetamagicApplication>>("metamagic")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<SpontaneousSpellConsumptionDefinition>
        {
            static SpontaneousSpellConsumptionDefinition read(const Json &v)
            {
                Fields f(v);
                SpontaneousSpellConsumptionDefinition result{
                    f.get<std::string>("spellId"),
                    f.fallback<std::vector<MetamagicApplication>>("metamagic")};
                f.finish();
                return result;
            }
        };
        template<> struct Reader<FlexibleSpellConsumptionDefinition>
        {
            static FlexibleSpellConsumptionDefinition read(const Json &v)
            {
                Fields f(v);
                FlexibleSpellConsumptionDefinition result{
                    f.get<SpellSlotId>("preparation"),
                    f.fallback<std::vector<MetamagicApplication>>("metamagic"),
                    f.fallback<std::optional<std::string>>("mixingPermissionId")};
                f.finish();
                return result;
            }
        };
        using Mutation = void (*)(CharacterSheet &, const Fields &);
        using Cast = SpellCastResult (*)(CharacterSheet &, const Fields &);
        using Action = std::variant<Mutation, Cast>;
        const std::map<std::string, Action> Actions{
            {"addClassLevel", [](CharacterSheet &s, const Fields &f) { s.addClassLevel(f.get<CharacterClassType>("type"), f.fallback<std::optional<int>>("hitDieResult")); }},
            {"removeClassLevel", [](CharacterSheet &s, const Fields &f) { s.removeClassLevel(f.get<CharacterClassType>("type")); }},
            {"setClassHitDieResult", [](CharacterSheet &s, const Fields &f) { s.setClassHitDieResult(f.get<CharacterClassType>("type"), f.get<int>("classLevel"), f.get<int>("result")); }},
            {"setFavoredClass", [](CharacterSheet &s, const Fields &f) { s.setFavoredClass(f.get<CharacterClassType>("type")); }},
            {"setFavoredClasses", [](CharacterSheet &s, const Fields &f) { s.setFavoredClasses(f.get<std::set<CharacterClassType>>("types")); }},
            {"selectFavoredClassBonus", [](CharacterSheet &s, const Fields &f) { s.selectFavoredClassBonus(f.get<CharacterClassType>("type"), f.get<int>("classLevel"), f.get<std::string>("optionId")); }},
            {"clearFavoredClassBonus", [](CharacterSheet &s, const Fields &f) { s.clearFavoredClassBonus(f.get<CharacterClassType>("type"), f.get<int>("classLevel")); }},
            {"addClassArchetype", [](CharacterSheet &s, const Fields &f) { s.addClassArchetype(f.get<CharacterClassType>("type"), f.get<std::string>("archetypeId")); }},
            {"removeClassArchetype", [](CharacterSheet &s, const Fields &f) { s.removeClassArchetype(f.get<CharacterClassType>("type"), f.get<std::string>("archetypeId")); }},
            {"addEnhancementGroup", [](CharacterSheet &s, const Fields &f) { s.addEnhancementGroup(f.get<EnhancementGroupDefinition>("data")); }},
            {"removeEnhancementGroup", [](CharacterSheet &s, const Fields &f) { s.removeEnhancementGroup(f.get<std::string>("groupId")); }},
            {"addEnhancement", [](CharacterSheet &s, const Fields &f) { s.addEnhancement(f.get<std::string>("groupId"), f.get<EffectDefinition>("data")); }},
            {"removeEnhancement", [](CharacterSheet &s, const Fields &f) { s.removeEnhancement(f.get<std::string>("groupId"), f.get<std::string>("id")); }},
            {"setEnhancementGroupActive", [](CharacterSheet &s, const Fields &f) { s.setEnhancementGroupActive(f.get<std::string>("groupId"), f.get<bool>("active")); }},
            {"selectClassOption", [](CharacterSheet &s, const Fields &f) { s.selectClassOption(f.get<CharacterClassType>("type"), f.get<ClassOptionDefinition>("definition")); }},
            {"unselectClassOption", [](CharacterSheet &s, const Fields &f) { s.unselectClassOption(f.get<CharacterClassType>("type"), f.get<ClassOptionDefinition>("definition")); }},
            {"setNotes", [](CharacterSheet &s, const Fields &f) { s.setNotes(f.get<std::string>("notes")); }},
            {"setPortrait", [](CharacterSheet &s, const Fields &f) { s.setPortrait(f.get<CharacterImage>("image")); }},
            {"setToken", [](CharacterSheet &s, const Fields &f) { s.setToken(f.get<CharacterImage>("image")); }},
            {"clearPortrait", [](CharacterSheet &s, const Fields &) { s.clearPortrait(); }},
            {"clearToken", [](CharacterSheet &s, const Fields &) { s.clearToken(); }},
            {"setName", [](CharacterSheet &s, const Fields &f) { s.setName(f.get<std::string>("name")); }},
            {"setPlayerName", [](CharacterSheet &s, const Fields &f) { s.setPlayerName(f.get<std::string>("playerName")); }},
            {"setAlignment", [](CharacterSheet &s, const Fields &f) { s.setAlignment(f.get<std::optional<Alignment>>("alignment")); }},
            {"setDeity", [](CharacterSheet &s, const Fields &f) { s.setDeity(f.get<std::optional<std::string>>("deity")); }},
            {"setHomeland", [](CharacterSheet &s, const Fields &f) { s.setHomeland(f.get<std::optional<std::string>>("homeland")); }},
            {"setGender", [](CharacterSheet &s, const Fields &f) { s.setGender(f.get<std::optional<std::string>>("gender")); }},
            {"setAge", [](CharacterSheet &s, const Fields &f) { s.setAge(f.get<std::optional<int>>("age")); }},
            {"setHeightCentimeters", [](CharacterSheet &s, const Fields &f) { s.setHeightCentimeters(f.get<std::optional<int>>("heightCentimeters")); }},
            {"setWeightGrams", [](CharacterSheet &s, const Fields &f) { s.setWeightGrams(f.get<std::optional<std::int64_t>>("weightGrams")); }},
            {"setHair", [](CharacterSheet &s, const Fields &f) { s.setHair(f.get<std::optional<std::string>>("hair")); }},
            {"setEyes", [](CharacterSheet &s, const Fields &f) { s.setEyes(f.get<std::optional<std::string>>("eyes")); }},
            {"setAppearance", [](CharacterSheet &s, const Fields &f) { s.setAppearance(f.get<std::optional<std::string>>("appearance")); }},
            {"setRace", [](CharacterSheet &s, const Fields &f) { s.setRace(f.get<std::string>("raceDefinitionId")); }},
            {"clearRace", [](CharacterSheet &s, const Fields &) { s.clearRace(); }},
            {"addCustomFeatDefinition", [](CharacterSheet &s, const Fields &f) { s.addCustomFeatDefinition(f.get<FeatDefinition>("definition")); }},
            {"addExtraFeatSlot", [](CharacterSheet &s, const Fields &f) { s.addExtraFeatSlot(f.get<std::string>("slotId")); }},
            {"removeExtraFeatSlot", [](CharacterSheet &s, const Fields &f) { s.removeExtraFeatSlot(f.get<std::string>("slotId")); }},
            {"selectFeat", [](CharacterSheet &s, const Fields &f) { s.selectFeat(f.get<std::string>("slotId"), f.get<std::string>("featId"), f.fallback<FeatChoices>("choices")); }},
            {"removeFeat", [](CharacterSheet &s, const Fields &f) { s.removeFeat(f.get<std::string>("slotId")); }},
            {"addLanguage", [](CharacterSheet &s, const Fields &f) { s.addLanguage(f.get<std::string>("languageId"), f.get<LanguageOrigin>("origin")); }},
            {"removeLanguage", [](CharacterSheet &s, const Fields &f) { s.removeLanguage(f.get<std::string>("languageId")); }},
            {"addSpellToRepertoire", [](CharacterSheet &s, const Fields &f) { s.addSpellToRepertoire(f.get<std::string>("castingId"), f.get<std::string>("spellId")); }},
            {"removeSpellFromRepertoire", [](CharacterSheet &s, const Fields &f) { s.removeSpellFromRepertoire(f.get<std::string>("castingId"), f.get<std::string>("spellId")); }},
            {"selectRepertoireSpell", [](CharacterSheet &s, const Fields &f) { s.selectRepertoireSpell(f.get<std::string>("castingId"), f.get<RepertoireSelectionDefinition>("selection")); }},
            {"removeRepertoireSelection", [](CharacterSheet &s, const Fields &f) { s.removeRepertoireSelection(f.get<std::string>("castingId"), f.get<RepertoireSelectionDefinition>("selection")); }},
            {"prepareSpell", [](CharacterSheet &s, const Fields &f) { s.prepareSpell(f.get<std::string>("castingId"), f.get<std::vector<SpellSlotId>>("slots"), f.get<SpellPreparationDefinition>("definition")); }},
            {"prepareFlexibleSpell", [](CharacterSheet &s, const Fields &f) { s.prepareFlexibleSpell(f.get<std::string>("castingId"), f.get<SpellSlotId>("preparation"), f.get<SpellPreparationDefinition>("definition")); }},
            {"consumePreparedSpell", [](CharacterSheet &s, const Fields &f) { return s.consumePreparedSpell(f.get<std::string>("castingId"), f.get<SpellSlotId>("slot"), f.fallback<PreparedSpellConsumptionDefinition>("definition")); }},
            {"castCantrip", [](CharacterSheet &s, const Fields &f) { return s.castCantrip(f.get<std::string>("castingId"), f.get<SpontaneousSpellConsumptionDefinition>("definition")); }},
            {"castFlexibleCantrip", [](CharacterSheet &s, const Fields &f) { return s.castFlexibleCantrip(f.get<std::string>("castingId"), f.get<FlexibleSpellConsumptionDefinition>("definition")); }},
            {"consumeSpontaneousSpell", [](CharacterSheet &s, const Fields &f) { return s.consumeSpontaneousSpell(f.get<std::string>("castingId"), f.get<SpellSlotId>("slot"), f.get<SpontaneousSpellConsumptionDefinition>("definition")); }},
            {"consumeFlexibleSpell", [](CharacterSheet &s, const Fields &f) { return s.consumeFlexibleSpell(f.get<std::string>("castingId"), f.get<SpellSlotId>("slot"), f.get<FlexibleSpellConsumptionDefinition>("definition")); }},
            {"clearSpellSlot", [](CharacterSheet &s, const Fields &f) { s.clearSpellSlot(f.get<std::string>("castingId"), f.get<SpellSlotId>("slot")); }},
            {"clearFlexiblePreparation", [](CharacterSheet &s, const Fields &f) { s.clearFlexiblePreparation(f.get<std::string>("castingId"), f.get<SpellSlotId>("preparation")); }},
            {"resetSpellSlots", [](CharacterSheet &s, const Fields &f) { s.resetSpellSlots(f.get<std::string>("castingId")); }},
            {"consumeGrantedSpell", [](CharacterSheet &s, const Fields &f) { return s.consumeGrantedSpell(f.get<std::string>("id")); }},
            {"refillGrantedSpell", [](CharacterSheet &s, const Fields &f) { s.refillGrantedSpell(f.get<std::string>("id")); }},
            {"restoreGrantedSpell", [](CharacterSheet &s, const Fields &f) { s.restoreGrantedSpell(f.get<std::string>("id"), f.get<int>("amount")); }},
            {"refillItemUsagePool", [](CharacterSheet &s, const Fields &f) { s.refillItemUsagePool(f.get<std::string>("itemId"), f.get<std::string>("poolId")); }},
            {"restoreItemUsagePool", [](CharacterSheet &s, const Fields &f) { s.restoreItemUsagePool(f.get<std::string>("itemId"), f.get<std::string>("poolId"), f.get<int>("amount")); }},
            {"selectAlternateRacialFeature", [](CharacterSheet &s, const Fields &f) { s.selectAlternateRacialFeature(f.get<std::string>("featureId")); }},
            {"removeAlternateRacialFeature", [](CharacterSheet &s, const Fields &f) { s.removeAlternateRacialFeature(f.get<std::string>("featureId")); }},
            {"setRacialChoice", [](CharacterSheet &s, const Fields &f) { s.setRacialChoice(f.get<std::string>("elementId"), f.get<std::string>("choiceId"), f.get<std::vector<std::string>>("optionIds")); }},
            {"setAbilityBaseValue", [](CharacterSheet &s, const Fields &f) { s.setAbilityBaseValue(f.get<AbilityType>("type"), f.get<int>("baseValue")); }},
            {"heal", [](CharacterSheet &s, const Fields &f) { s.heal(f.get<int>("amount")); }},
            {"addTemporaryHitPoints", [](CharacterSheet &s, const Fields &f) { s.addTemporaryHitPoints(f.get<std::string>("source"), f.get<int>("amount")); }},
            {"removeTemporaryHitPoints", [](CharacterSheet &s, const Fields &f) { s.removeTemporaryHitPoints(f.get<std::string>("source")); }},
            {"damage", [](CharacterSheet &s, const Fields &f) { s.damage(f.get<int>("amount"), f.get<DamageLethality>("lethality")); }},
            {"setSkillRanks", [](CharacterSheet &s, const Fields &f) { s.setSkillRanks(f.get<SkillType>("type"), f.get<int>("ranks")); }},
            {"addCustomClassSkill", [](CharacterSheet &s, const Fields &f) { s.addCustomClassSkill(f.get<SkillType>("type"), f.fallback<std::optional<std::string>>("specializationId")); }},
            {"removeCustomClassSkill", [](CharacterSheet &s, const Fields &f) { s.removeCustomClassSkill(f.get<SkillType>("type"), f.fallback<std::optional<std::string>>("specializationId")); }},
            {"addSkillSpecialization", [](CharacterSheet &s, const Fields &f) { s.addSkillSpecialization(f.get<SkillType>("type"), f.get<SkillSpecializationDefinition>("definition")); }},
            {"removeSkillSpecialization", [](CharacterSheet &s, const Fields &f) { s.removeSkillSpecialization(f.get<SkillType>("type"), f.get<std::string>("specializationId")); }},
            {"setSkillSpecializationRanks", [](CharacterSheet &s, const Fields &f) { s.setSkillSpecializationRanks(f.get<SkillType>("type"), f.get<std::string>("specializationId"), f.get<int>("ranks")); }},
            {"createAttack", [](CharacterSheet &s, const Fields &f) { s.createAttack(f.get<AttackDefinition>("definition")); }},
            {"removeAttack", [](CharacterSheet &s, const Fields &f) { s.removeAttack(f.get<std::string>("attackId")); }},
            {"renameAttack", [](CharacterSheet &s, const Fields &f) { s.renameAttack(f.get<std::string>("attackId"), f.get<std::string>("name")); }},
            {"reorderAttack", [](CharacterSheet &s, const Fields &f) { s.reorderAttack(f.get<std::string>("attackId"), f.fallback<std::optional<std::string>>("beforeAttackId")); }},
            {"assignStrikeToAttack", [](CharacterSheet &s, const Fields &f) { s.assignStrikeToAttack(f.get<std::string>("attackId"), f.get<std::string>("slotId"), f.get<std::string>("strikeGrantId")); }},
            {"unassignStrikeFromAttack", [](CharacterSheet &s, const Fields &f) { s.unassignStrikeFromAttack(f.get<std::string>("attackId"), f.get<std::string>("slotId")); }},
            {"addCondition", [](CharacterSheet &s, const Fields &f) { s.addCondition(f.get<ConditionEntry>("entry")); }},
            {"removeCondition", [](CharacterSheet &s, const Fields &f) { s.removeCondition(f.get<std::string>("entryId")); }},
            {"addMoney", [](CharacterSheet &s, const Fields &f) { s.addMoney(f.get<CoinDenomination>("denomination"), f.get<int>("quantity"), f.get<std::string>("containerId")); }},
            {"addContainer", [](CharacterSheet &s, const Fields &f) { s.addContainer(f.get<ContainerDefinition>("definition")); }},
            {"addCustomSpellDefinition", [](CharacterSheet &s, const Fields &f) { s.addCustomSpellDefinition(f.get<SpellDefinition>("definition")); }},
            {"addCustomItemDefinition", [](CharacterSheet &s, const Fields &f) { s.addCustomItemDefinition(f.get<ItemDefinition>("definition")); }},
            {"addItem", [](CharacterSheet &s, const Fields &f) { s.addItem(f.get<ItemInstanceDefinition>("definition"), f.fallback<std::optional<std::string>>("containerId")); }},
            {"equipItem", [](CharacterSheet &s, const Fields &f) { s.equipItem(f.get<std::string>("itemId")); }},
            {"unequipItem", [](CharacterSheet &s, const Fields &f) { s.unequipItem(f.get<std::string>("itemId"), f.fallback<std::optional<std::string>>("containerId")); }},
            {"moveItem", [](CharacterSheet &s, const Fields &f) { s.moveItem(f.get<std::string>("itemId"), f.fallback<std::optional<std::string>>("containerId")); }},
            {"reorderItem", [](CharacterSheet &s, const Fields &f) { s.reorderItem(f.get<std::string>("itemId"), f.fallback<std::optional<std::string>>("beforeItemId")); }},
            {"removeItem", [](CharacterSheet &s, const Fields &f) { s.removeItem(f.get<std::string>("itemId")); }},
            {"setItemQuantity", [](CharacterSheet &s, const Fields &f) { s.setItemQuantity(f.get<std::string>("itemId"), f.get<int>("quantity")); }},
            {"removeMoney", [](CharacterSheet &s, const Fields &f) { s.removeMoney(f.get<CoinDenomination>("denomination"), f.get<int>("quantity"), f.get<std::string>("containerId")); }},
        };
    }

    Json applySheetChanges(CharacterSheet &sheet, const Json &changes)
    {
        if (!changes.is_array() || changes.empty()) throw std::invalid_argument("Expected one or more sheet changes");
        Json results = Json::array();
        std::size_t resultBytes = 0;
        for (std::size_t i = 0; i < changes.size(); ++i)
        {
            const auto &change = changes[i];
            if (!change.is_object() || change.size() != 2) throw std::invalid_argument("Invalid sheet action");
            const auto method = Actions.find(change.at("method").get<std::string>());
            if (method == Actions.end()) throw std::invalid_argument("Unknown sheet action");
            Fields fields(change.at("args"));
            if (const auto *cast = std::get_if<Cast>(&method->second))
            {
                Json entry{{"index", i}};
                try { entry["spellCast"] = spellCastResultToJson((*cast)(sheet, fields)); }
                catch (const SpellCastExportError &) { entry["spellCastError"] = "exportFailed"; }
                resultBytes += entry.dump().size() + 1;
                if (resultBytes > MaximumFrameBytes) throw std::invalid_argument("Sheet update results are too large");
                results.push_back(std::move(entry));
            }
            else std::get<Mutation>(method->second)(sheet, fields);
            fields.finish();
        }
        return results;
    }
}
