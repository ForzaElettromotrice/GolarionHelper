#include "golarion/play/campaign_library_client.hpp"
#include "golarion/play/client_protocol.hpp"
#include "client_connection.hpp"
#include "client_wire.hpp"
#include "library_create_kind_json.hpp"
#include "client_library_access.hpp"
#include "image_transfer.hpp"
#include "dispatch_support.hpp"
#include <algorithm>
#include <fstream>

namespace golarion::play
{
    std::future<nlohmann::json> CampaignLibraryClient::duplicateSheet(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "library.duplicateSheet", {{"id", std::move(id)}});
    }

    std::future<nlohmann::json> CampaignLibraryClient::create(ClientProtocol &protocol, LibraryCreateKind kind, std::string name, std::optional<std::string> parent)
    {
        nlohmann::json payload{{"kind", detail::createKindName(kind)}, {"name", std::move(name)}};
        if (parent) payload["parentId"] = *parent;
        return ClientWire::request(protocol, "library.create", std::move(payload));
    }

    std::future<nlohmann::json> CampaignLibraryClient::move(ClientProtocol &protocol, std::string id, std::optional<std::string> folder)
    {
        return ClientWire::request(protocol, "library.move", {{"id", id}, {"parentId", folder ? nlohmann::json(*folder) : nlohmann::json(nullptr)}});
    }

    std::future<nlohmann::json> CampaignLibraryClient::setAccess(ClientProtocol &protocol, std::string id, UserId user, std::optional<LibraryAccess> access)
    {
        nlohmann::json level = nullptr;
        if (access) switch (*access)
        {
            case LibraryAccess::Read: level = "read"; break;
            case LibraryAccess::Write: level = "write"; break;
            default: throw std::invalid_argument("Unknown library access");
        }
        return ClientWire::request(protocol, "library.setAccess", {{"id", id}, {"userId", user}, {"access", std::move(level)}});
    }

    std::future<nlohmann::json> CampaignLibraryClient::remove(ClientProtocol &protocol, std::string id)
    {
        return ClientWire::request(protocol, "library.delete", {{"id", std::move(id)}});
    }

    void CampaignLibraryClient::applyList(const nlohmann::json &reply)
    {
        SessionLibraryList result;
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
                result.sheets[i].access = detail::parseAccess(reply.at("sheets").at(i).at("access"));
            if (reply.contains("images"))
            {
                parseEntries("images", "folderId", result.images);
                for (std::size_t i = 0; i < result.images.size(); ++i)
                {
                    const auto &image = reply.at("images").at(i);
                    result.images[i].access = detail::parseAccess(image.at("access"));
                    result.images[i].pixelWidth = image.value("pixelWidth", 0u);
                    result.images[i].pixelHeight = image.value("pixelHeight", 0u);
                }
            }
            if (reply.contains("audio")) {
                parseEntries("audio", "folderId", result.audio);
                for (std::size_t i = 0; i < result.audio.size(); ++i)
                    result.audio[i].access = detail::parseAccess(reply.at("audio").at(i).at("access"));
            }
            parseEntries("folders", "parentId", result.folders);
        }
        catch (const nlohmann::json::exception &)
        {
            throw ProtocolError(ProtocolErrorCode::InvalidRequest, "Invalid library list event");
        }
        view_ = std::make_shared<const SessionLibraryList>(std::move(result));
    }

    std::future<nlohmann::json> CampaignLibraryClient::importImage(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder)
    {
        return upload(protocol, std::move(file), std::move(folder), "library.importImage");
    }

    std::future<nlohmann::json> CampaignLibraryClient::importAudio(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder)
    {
        return upload(protocol, std::move(file), std::move(folder), "library.importAudio");
    }

    std::future<nlohmann::json> CampaignLibraryClient::upload(ClientProtocol &protocol, std::filesystem::path file, std::optional<std::string> folder, const char *command)
    {
        detail::requireOutsideDispatch(protocol);
        const std::lock_guard lock(protocol.connectionMutex_);
        if (!protocol.connection_) throw std::logic_error("Client is not connected");
        if (!protocol.nextRequestId_) throw std::overflow_error("Client request ID space is exhausted");
        const auto prefix = "media-" + std::to_string(protocol.nextRequestId_++) + "-";
        return std::async(std::launch::async, [peer = std::weak_ptr(protocol.connection_), prefix, command, file = std::move(file), folder = std::move(folder)] {
            if (!std::filesystem::is_regular_file(file)) throw std::invalid_argument("Expected a regular media file");
            const auto size = std::filesystem::file_size(file);
            if (!size || size > detail::ImageLimitBytes) throw std::invalid_argument("Invalid media size");
            std::ifstream input(file, std::ios::binary);
            const auto filename = file.filename().u8string();
            std::string token;
            for (std::size_t offset = 0; offset < size;)
            {
                std::string buffer(std::min<std::size_t>(detail::ImageChunkBytes, size - offset), '\0');
                if (!input.read(buffer.data(), buffer.size())) throw std::runtime_error("Could not read media file");
                const bool final = offset + buffer.size() == size;
                nlohmann::json chunk{{"final", final}};
                if (!offset) {
                    chunk["name"] = std::string(filename.begin(), filename.end());
                    if (folder) chunk["folderId"] = *folder;
                } else { chunk["token"] = token; chunk["offset"] = offset; }
                constexpr char digits[] = "0123456789abcdef";
                std::string data;
                data.reserve(buffer.size()*2);
                for (unsigned char c : buffer) { data += digits[c >> 4]; data += digits[c & 15]; }
                chunk["data"] = std::move(data);
                auto connection = peer.lock();
                if (!connection) throw std::runtime_error("Client disconnected during media upload");
                auto reply = connection->enqueueCommand(command, std::move(chunk), prefix + std::to_string(offset));
                connection.reset();
                auto result = reply.get();
                if (final) return result;
                token = result.at("token").get<std::string>();
                offset += buffer.size();
            }
            throw std::logic_error("Incomplete media upload");
        });
    }
}
