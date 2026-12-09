#pragma once

#include "golarion/play/library_create_kind.hpp"
#include <stdexcept>
#include <string_view>

namespace golarion::play::detail
{
    inline const char *createKindName(LibraryCreateKind kind)
    {
        switch (kind)
        {
            case LibraryCreateKind::Folder: return "folder";
            case LibraryCreateKind::Sheet: return "sheet";
        }
        throw std::invalid_argument("Unknown library creation kind");
    }

    inline LibraryCreateKind parseCreateKind(std::string_view value)
    {
        for (auto kind : {LibraryCreateKind::Folder, LibraryCreateKind::Sheet})
            if (value == createKindName(kind)) return kind;
        throw std::invalid_argument("Expected folder or sheet");
    }
}
