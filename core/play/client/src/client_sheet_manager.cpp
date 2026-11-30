#include "golarion/play/client_sheet_manager.hpp"
#include "golarion/play/protocol_error.hpp"

#include <nlohmann/json.hpp>
#include <utility>

namespace golarion::play
{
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
            parseEntries("folders", "parentId", result.folders);
        }
        catch (const nlohmann::json::exception &)
        {
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid sheet list event");
        }
        view_ = std::make_shared<const SessionSheetList>(std::move(result));
    }
}
