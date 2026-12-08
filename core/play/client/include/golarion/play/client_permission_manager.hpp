#pragma once

#include "golarion/play/permission_set.hpp"
#include "golarion/play/user_id.hpp"
#include <nlohmann/json_fwd.hpp>
#include <future>
#include <optional>

namespace golarion::play
{
    class ClientProtocol;
    class ClientPermissionManager final
    {
    public:
        static std::future<nlohmann::json> getPermissions(ClientProtocol &protocol, std::optional<UserId> user);
        static std::future<nlohmann::json> updatePermissions(ClientProtocol &protocol, UserId user, PermissionSet grant, PermissionSet revoke);
        static std::future<nlohmann::json> applyPermissionPreset(ClientProtocol &protocol, UserId user, PermissionPreset preset);
    };
}
