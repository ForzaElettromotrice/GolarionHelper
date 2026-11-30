#pragma once

#include <nlohmann/json_fwd.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    struct SessionSheetEntry
    {
        std::string id, name;
        std::optional<std::string> folderId;
    };

    struct SessionFolderEntry
    {
        std::string id, name;
        std::optional<std::string> parentId;
    };

    struct SessionSheetList
    {
        std::vector<SessionSheetEntry> sheets;
        std::vector<SessionFolderEntry> folders;
    };

    class ClientSheetManager final
    {
    public:
        void applyList(const nlohmann::json &payload);
        std::shared_ptr<const SessionSheetList> toView() const { return view_; }

    private:
        std::shared_ptr<const SessionSheetList> view_;
    };
}
