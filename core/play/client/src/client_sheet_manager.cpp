#include "client_wire.hpp"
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

        SessionSheetAccess parseAccess(const nlohmann::json &value)
        {
            if (value == "read") return SessionSheetAccess::Read;
            if (value == "write") return SessionSheetAccess::Write;
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet access");
        }
    }

    void ClientSheetManager::applyOpen(const std::string &id, const nlohmann::json &result)
    {
        if (result.at("id") != id || !result.at("sheet").is_object())
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet open reply");
        opened_.insert_or_assign(id, OpenSheetView{parseAccess(result.at("access")), makeReplica(result.at("sheet"))});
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
    void ClientSheetManager::applyList(const nlohmann::json &reply)
    {
        SessionSheetList result;
        try
        {
            const auto parseEntries = [&](const char *key, const char *parentKey, auto &entries)
            {
                const auto &array = reply.at(key).get_ref<const nlohmann::json::array_t &>();
                entries.reserve(array.size());
                for (const auto &entry : array)
                {
                    std::optional<std::string> parent;
                    if (entry.contains(parentKey)) parent = entry.at(parentKey).get<std::string>();
                    entries.push_back({entry.at("id").get<std::string>(), entry.at("name").get<std::string>(), std::move(parent)});
                }
            };
            parseEntries("sheets", "folderId", result.sheets);
            for (std::size_t i = 0; i < result.sheets.size(); ++i)
                result.sheets[i].access = parseAccess(reply.at("sheets").at(i).at("access"));
            parseEntries("folders", "parentId", result.folders);
        }
        catch (const nlohmann::json::exception &)
        {
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet list event");
        }
        view_ = std::make_shared<const SessionSheetList>(std::move(result));
        std::map<std::string, SessionSheetAccess> visible;
        for (const auto &entry : view_->sheets) visible.emplace(entry.id, entry.access);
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

    std::future<nlohmann::json> ClientSheetManager::createSheet(ClientProtocol &protocol, std::string name, std::optional<std::string> parent)
    {
        nlohmann::json payload{{"name", name}};
        if (parent) payload["folderId"] = *parent;
        return ClientWire::request(protocol, "sheets.create", std::move(payload));
    }

    std::future<nlohmann::json> ClientSheetManager::createFolder(ClientProtocol &protocol, std::string name, std::optional<std::string> parent)
    {
        nlohmann::json payload{{"name", name}};
        if (parent) payload["parentId"] = *parent;
        return ClientWire::request(protocol, "sheets.folders.create", std::move(payload));
    }

    std::future<nlohmann::json> ClientSheetManager::deleteSheet(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "sheets.delete", {{"id", id}});
    }

    std::future<nlohmann::json> ClientSheetManager::deleteFolder(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "sheets.folders.delete", {{"id", id}});
    }

    std::future<nlohmann::json> ClientSheetManager::moveSheetEntry(ClientProtocol &protocol, std::string id, std::optional<std::string> folder)
    {
        return ClientWire::request(protocol, "sheets.move", {{"id", id}, {"folderId", folder ? nlohmann::json(*folder) : nlohmann::json(nullptr)}});
    }

    std::future<nlohmann::json> ClientSheetManager::setSheetAccess(ClientProtocol &protocol, std::string id, UserId user, std::optional<SessionSheetAccess> access)
    {
        nlohmann::json level = nullptr;
        if (access) switch (*access)
        {
            case SessionSheetAccess::Read: level = "read"; break;
            case SessionSheetAccess::Write: level = "write"; break;
            default: throw std::invalid_argument("Unknown sheet access");
        }
        return ClientWire::request(protocol, "sheets.setAccess", {{"id", id}, {"userId", user}, {"access", std::move(level)}});
    }
}
