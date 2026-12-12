#pragma once
#include "golarion/play/client_library_view.hpp"
#include "golarion/play/library_create_kind.hpp"
#include "golarion/play/user_id.hpp"
#include <memory>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <nlohmann/json_fwd.hpp>

namespace golarion::play
{
    class ClientProtocol;
    class CampaignLibraryClient final
    {
    public:
        static std::future<nlohmann::json> create(ClientProtocol &protocol, LibraryCreateKind kind, std::string name, std::optional<std::string> parent);
        static std::future<nlohmann::json> importImage(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder);
        static std::future<nlohmann::json> importAudio(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder);
        static std::future<nlohmann::json> move(ClientProtocol &protocol, std::string id, std::optional<std::string> folder);
        static std::future<nlohmann::json> setAccess(ClientProtocol &protocol, std::string id, UserId user, std::optional<LibraryAccess> access);
        static std::future<nlohmann::json> remove(ClientProtocol &protocol, std::string id);
        static std::future<nlohmann::json> duplicateSheet(ClientProtocol &protocol, std::string id);
        void applyList(const nlohmann::json &payload);
        std::shared_ptr<const SessionLibraryList> toView() const { return view_; }

    private:
        static std::future<nlohmann::json> upload(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder, const char *command);
        std::shared_ptr<const SessionLibraryList> view_;
    };
}
