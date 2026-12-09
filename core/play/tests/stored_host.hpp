#pragma once

#include "golarion/play/permission_manager.hpp"
#include "golarion/play/server_protocol.hpp"

#include <fstream>

namespace golarion::play::test
{
    inline std::filesystem::path identityFile(const std::filesystem::path &directory, const char *name)
    {
        if (directory.empty()) return {};
        std::filesystem::create_directories(directory / "identity");
        return directory / "identity" / name;
    }

    inline nlohmann::json readDocument(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        return nlohmann::json::parse(file);
    }

    struct StoredHost
    {
        explicit StoredHost(std::filesystem::path directory = {}, UserId host = "host")
            : directory(std::move(directory)), permissions(resources, std::move(host), identityFile(this->directory, "permissions.json")),
              protocol(resources, {}, identityFile(this->directory, "tokens.json")) {}
        std::filesystem::path directory;
        ResourceManager resources;
        PermissionManager permissions;
        ServerProtocol protocol;

        auto savedUsers() const { return readDocument(directory / "identity" / "permissions.json").at("users"); }
    };
}
