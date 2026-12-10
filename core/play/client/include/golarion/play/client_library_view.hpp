#pragma once

#include "golarion/play/library_access.hpp"
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    struct SessionLibraryFileEntry
    {
        std::string id, name;
        std::optional<std::string> folderId;
        LibraryAccess access = LibraryAccess::Read;
        unsigned pixelWidth = 0, pixelHeight = 0;
    };

    struct SessionFolderEntry
    {
        std::string id, name;
        std::optional<std::string> parentId;
    };

    struct SessionLibraryList
    {
        std::vector<SessionLibraryFileEntry> sheets;
        std::vector<SessionLibraryFileEntry> images;
        std::vector<SessionFolderEntry> folders;
        std::vector<SessionLibraryFileEntry> audio;
    };
}
