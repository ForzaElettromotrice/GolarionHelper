#pragma once
#include <filesystem>
#include <memory>
#include <nlohmann/json_fwd.hpp>
namespace golarion::play::detail
{
    bool appendMediaChunk(const nlohmann::json *result, std::shared_ptr<const std::filesystem::path> &file, std::size_t &offset, std::size_t &total);
}
