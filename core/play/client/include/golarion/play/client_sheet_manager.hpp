#pragma once

#include "golarion/play/user_id.hpp"
#include <future>
#include <nlohmann/json_fwd.hpp>
#include <memory>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace golarion::play
{
    class ClientSheetReplica;
    enum class SessionSheetAccess { Read, Write };
    struct OpenSheetView
    {
        SessionSheetAccess access;
        std::shared_ptr<const ClientSheetReplica> replica;
        bool operator==(const OpenSheetView &) const = default;
    };
    using OpenSheetViews = std::map<std::string, OpenSheetView>;
    struct SessionSheetEntry
    {
        std::string id, name;
        std::optional<std::string> folderId;
        SessionSheetAccess access = SessionSheetAccess::Read;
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

    class ClientProtocol;
    class ClientSheetManager final
    {
    public:
        static std::future<nlohmann::json> openSheet(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> updateSheet(ClientProtocol &protocol, std::string id, nlohmann::json changes);
        static std::future<nlohmann::json> closeSheet(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> createSheet(ClientProtocol &protocol, std::string name, std::optional<std::string> parent);
        static std::future<nlohmann::json> createFolder(ClientProtocol &protocol, std::string name, std::optional<std::string> parent);
        static std::future<nlohmann::json> deleteSheet(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> deleteFolder(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> moveSheetEntry(ClientProtocol &protocol, std::string id, std::optional<std::string> folder);
        static std::future<nlohmann::json> setSheetAccess(ClientProtocol &protocol, std::string id, UserId user, std::optional<SessionSheetAccess> access);

        void applyList(const nlohmann::json &payload);
        void applyOpen(const std::string &id, const nlohmann::json &result);
        void applyClose(const std::string &id, const nlohmann::json &result);
        void applyUpdate(const nlohmann::json &payload);
        const OpenSheetViews &openViews() const { return opened_; }
        std::shared_ptr<const SessionSheetList> toView() const { return view_; }

    private:
        std::shared_ptr<const SessionSheetList> view_;
        OpenSheetViews opened_;
    };
}
