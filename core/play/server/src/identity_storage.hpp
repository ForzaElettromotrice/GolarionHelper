#pragma once

#include "identity_data.hpp"

#include <filesystem>

namespace golarion::play::detail
{
    PermissionManagerData readPermissions(const std::filesystem::path &path);
    ServerProtocolData readTokens(const std::filesystem::path &path);
    void writePermissions(const std::filesystem::path &path, const PermissionManagerData &data);
    void writeTokens(const std::filesystem::path &path, const ServerProtocolData &data);
}
