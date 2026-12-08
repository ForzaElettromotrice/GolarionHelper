#include "golarion/play/client_permission_manager.hpp"
#include "client_wire.hpp"
#include <nlohmann/json.hpp>

namespace golarion::play
{
    std::future<nlohmann::json> ClientPermissionManager::getPermissions(ClientProtocol &protocol, std::optional<UserId> user)
    {
        nlohmann::json payload = nlohmann::json::object();
        if (user) payload["targetUserId"] = *user;
        return ClientWire::request(protocol, "permissions.get", std::move(payload));
    }

    std::future<nlohmann::json> ClientPermissionManager::updatePermissions(ClientProtocol &protocol, UserId user, PermissionSet grant, PermissionSet revoke)
    {
        return ClientWire::request(protocol, "permissions.update", {{"targetUserId", user}, {"grant", grant.toMask()}, {"revoke", revoke.toMask()}});
    }

    std::future<nlohmann::json> ClientPermissionManager::applyPermissionPreset(ClientProtocol &protocol, UserId user, PermissionPreset preset)
    {
        const char *name;
        switch (preset)
        {
            case PermissionPreset::Master: name = "master"; break;
            case PermissionPreset::Player: name = "player"; break;
            case PermissionPreset::Spectator: name = "spectator"; break;
            default: throw std::invalid_argument("Unknown permission preset");
        }
        return ClientWire::request(protocol, "permissions.applyPreset", {{"targetUserId", user}, {"preset", name}});
    }
}
