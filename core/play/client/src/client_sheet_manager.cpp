#include "client_wire.hpp"
#include "client_library_access.hpp"
#include <nlohmann/json.hpp>
#include "golarion/play/client_sheet_manager.hpp"
#include "golarion/play/protocol_error.hpp"
#include "golarion/play/client_sheet_replica.hpp"
#include "golarion/persistence/json.hpp"

#include <utility>

namespace golarion::play
{
    namespace
    {
        std::shared_ptr<const ClientSheetReplica> makeReplica(const nlohmann::json &snapshot)
        {
            return std::make_shared<const ClientSheetReplica>(persistence::fromJson(snapshot.dump()));
        }
    }

    void ClientSheetManager::applyOpen(const std::string &id, const nlohmann::json &result)
    {
        if (result.at("id") != id || !result.at("sheet").is_object())
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet open reply");
        opened_.insert_or_assign(id, OpenSheetView{detail::parseAccess(result.at("access")), makeReplica(result.at("sheet"))});
    }

    void ClientSheetManager::applyClose(const std::string &id, const nlohmann::json &result)
    {
        if (result.at("id") != id || !result.at("closed").is_boolean())
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet close reply");
        opened_.erase(id);
    }

    void ClientSheetManager::applyUpdate(const nlohmann::json &payload)
    {
        const auto it = opened_.find(payload.at("id").get<std::string>());
        if (it != opened_.end()) it->second.replica = makeReplica(payload.at("sheet"));
    }

    void ClientSheetManager::reconcileOpenSheets(const std::vector<SessionLibraryFileEntry> &sheets)
    {
        if (opened_.empty()) return;
        std::map<std::string, LibraryAccess> visible;
        for (const auto &entry : sheets) visible.emplace(entry.id, entry.access);
        for (auto it = opened_.begin(); it != opened_.end();)
        {
            const auto entry = visible.find(it->first);
            if (entry == visible.end()) it = opened_.erase(it);
            else { it->second.access = entry->second; ++it; }
        }
    }

    std::future<nlohmann::json> ClientSheetManager::openSheet(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "sheets.open", {{"id", id}});
    }

    std::future<nlohmann::json> ClientSheetManager::updateSheet(ClientProtocol &protocol, std::string id, nlohmann::json changes)
    {
        return ClientWire::request(protocol, "sheets.update", {{"id", id}, {"changes", std::move(changes)}});
    }

    std::future<nlohmann::json> ClientSheetManager::closeSheet(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "sheets.close", {{"id", id}});
    }

}
