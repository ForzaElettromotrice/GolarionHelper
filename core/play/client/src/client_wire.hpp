#pragma once

#include <nlohmann/json_fwd.hpp>
#include <future>
#include <string>

namespace golarion::play
{
    class ClientProtocol;
    // Internal wire boundary for domain commands and protocol-level tests.
    class ClientWire final
    {
    public:
        static std::future<nlohmann::json> request(ClientProtocol &protocol, std::string name, nlohmann::json payload);
    };
}
