#pragma once

#include <nlohmann/json_fwd.hpp>

namespace golarion
{
    struct SpellCastResult;
    struct SpellSaveDifficulty;
    struct SpellPenetrationCheck;
    nlohmann::json spellPenetrationCheckToJson(const SpellPenetrationCheck &check);
    struct ConcentrationCheck;
    nlohmann::json concentrationCheckToJson(const ConcentrationCheck &check);
    nlohmann::json spellSaveDifficultyToJson(const SpellSaveDifficulty &save);
    nlohmann::json spellCastResultToJson(const SpellCastResult &cast);
}
