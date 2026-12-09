#pragma once

#include "golarion/play/permission_set.hpp"
#include "golarion/play/user_id.hpp"
#include "golarion/play/user_token.hpp"

#include <vector>

namespace golarion::play
{
    struct UserPermissionsSaveData
    {
        UserId userId;
        PermissionSet permissions;
        std::string displayName;
    };

    struct UserTokenSaveData
    {
        UserId userId;
        std::string token;
    };

    struct PermissionManagerData
    {
        UserId hostId;
        std::vector<UserPermissionsSaveData> users;
    };

    struct ServerProtocolData
    {
        std::vector<UserTokenSaveData> tokens;
    };

}
