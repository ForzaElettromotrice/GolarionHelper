#pragma once
#include "golarion/play/client_library_view.hpp"
#include "golarion/play/protocol_error.hpp"
#include <nlohmann/json.hpp>

namespace golarion::play::detail
{
    inline LibraryAccess parseAccess(const nlohmann::json &value)
    {
        if (value == "read") return LibraryAccess::Read;
        if (value == "write") return LibraryAccess::Write;
        throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet access");
    }
}
