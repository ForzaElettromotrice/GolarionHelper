#pragma once

#include "golarion/play/campaign_library.hpp"
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace golarion::play::detail
{
    inline LibraryAccess readLibraryAccess(const nlohmann::json &value)
    {
        if (value == "read") return LibraryAccess::Read;
        if (value == "write") return LibraryAccess::Write;
        throw std::invalid_argument("Expected read or write access");
    }

    inline const char *libraryAccessName(LibraryAccess access)
    {
        return access == LibraryAccess::Write ? "write" : "read";
    }
}
