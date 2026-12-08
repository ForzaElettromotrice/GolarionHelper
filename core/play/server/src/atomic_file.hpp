#pragma once

#include <filesystem>
#include <string_view>

namespace golarion::play::detail
{
    // On failure the destination has not been replaced.
    void writeAtomicFile(const std::filesystem::path &path, std::string_view document);
}
