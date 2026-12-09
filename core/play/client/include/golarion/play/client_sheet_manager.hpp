#pragma once

#include "golarion/play/user_id.hpp"
#include "golarion/play/client_library_view.hpp"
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
    struct OpenSheetView
    {
        LibraryAccess access;
        std::shared_ptr<const ClientSheetReplica> replica;
        bool operator==(const OpenSheetView &) const = default;
    };
    using OpenSheetViews = std::map<std::string, OpenSheetView>;
    class ClientProtocol;
    class ClientSheetManager final
    {
    public:
        static std::future<nlohmann::json> openSheet(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> updateSheet(ClientProtocol &protocol, std::string id, nlohmann::json changes);
        static std::future<nlohmann::json> closeSheet(ClientProtocol &protocol, std::string id);

        void reconcileOpenSheets(const std::vector<SessionLibraryFileEntry> &sheets);
        void applyOpen(const std::string &id, const nlohmann::json &result);
        void applyClose(const std::string &id, const nlohmann::json &result);
        void applyUpdate(const nlohmann::json &payload);
        const OpenSheetViews &openViews() const { return opened_; }

    private:
        OpenSheetViews opened_;
    };
}
