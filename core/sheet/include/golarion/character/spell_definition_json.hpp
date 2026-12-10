#pragma once

#include "golarion/character/spell_definition.hpp"

#include <nlohmann/json_fwd.hpp>

namespace golarion
{
    std::string_view spellDescriptorId(SpellDescriptor descriptor);
    nlohmann::json spellSavingThrowToJson(const SpellSavingThrowDefinition &save);
    nlohmann::json spellDefinitionToJson(const SpellDefinition &definition);
    SpellDefinition spellDefinitionFromJson(const nlohmann::json &json);
}
