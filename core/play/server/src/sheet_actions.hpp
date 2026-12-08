#pragma once
#include <nlohmann/json_fwd.hpp>

namespace golarion { class CharacterSheet; }
namespace golarion::play::detail
{
    nlohmann::json applySheetChanges(CharacterSheet &sheet, const nlohmann::json &changes);
}
