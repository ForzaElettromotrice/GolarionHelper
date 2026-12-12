#include "golarion/play/session_server.hpp"

#include <utility>

namespace golarion::play
{
    namespace
    {
        std::filesystem::path preparePermissionsPath(const std::filesystem::path &directory, const UserId &host)
        {
            if (directory.empty()) return {};
            const auto identities = directory / "identity";
            const auto permissions = identities / "permissions.json";
            if (std::filesystem::exists(identities))
            {
                if (!std::filesystem::is_regular_file(permissions) || !std::filesystem::is_regular_file(identities / "tokens.json"))
                    throw std::runtime_error("incomplete campaign identity directory");
                return permissions;
            }

            std::filesystem::create_directories(directory);
            const auto stage = directory / ("identity.tmp." + UserToken::generate().value());
            if (!std::filesystem::create_directory(stage)) throw std::runtime_error("cannot stage campaign identities");
            try
            {
                // Publish a complete pair of files for a new campaign.
                {
                    ResourceManager resources;
                    PermissionManager accounts(resources, host, stage / "permissions.json");
                    ServerProtocol credentials(resources, std::nullopt, stage / "tokens.json");
                }
                std::filesystem::rename(stage, identities);
            }
            catch (...)
            {
                std::error_code ignored;
                std::filesystem::remove_all(stage, ignored);
                throw;
            }
            return permissions;
        }
    }

    SessionServer::SessionServer(UserId hostId, std::optional<SessionCode> hostCode, const std::filesystem::path &campaignDirectory) : permissionManager_(resourceManager_, hostId, preparePermissionsPath(campaignDirectory, hostId)), protocolManager_(resourceManager_, std::move(hostCode), campaignDirectory.empty() ? campaignDirectory : campaignDirectory / "identity" / "tokens.json"), campaignLibrary_(resourceManager_, campaignDirectory), sheetManager_(campaignLibrary_), roomManager_(campaignDirectory, campaignLibrary_), audioManager_(campaignDirectory, campaignLibrary_)
    {
        permissionManager_.registerCommands([this] { protocolManager_.publishSheetLists(); protocolManager_.publishRoomLists(); });
        campaignLibrary_.registerCommands(protocolManager_, sheetManager_, [this](const auto &ids) {
            sheetManager_.forgetEntries(ids);
            if (audioManager_.forget(ids)) protocolManager_.publishAudio();
            if (roomManager_.forgetLibraryEntries(ids)) protocolManager_.publishRoomLists();
        });
        audioManager_.registerCommands(protocolManager_, campaignLibrary_);
        roomManager_.registerCommands(protocolManager_, permissionManager_, campaignLibrary_, &sheetManager_);
        sheetManager_.registerCommands(protocolManager_, permissionManager_);
    }

    SessionServer::~SessionServer()
    {
        protocolManager_.shutdown(); // Join all workers before permission providers are destroyed.
    }

    std::uint16_t SessionServer::startHosting(std::string_view bindAddress, std::uint16_t port)
    {
        return protocolManager_.startHosting(bindAddress, port);
    }

    void SessionServer::stopHosting()
    {
        protocolManager_.stopHosting();
    }

    void SessionServer::registerSessionInfo(std::string name)
    {
        add_command("session.info", Permission::Any,
            [name = std::move(name)](const CommandContext &, const nlohmann::json &payload)
            {
                if (!payload.empty()) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "session.info requires an empty payload");
                return nlohmann::json{{"name", name}};
            });
    }

    void SessionServer::setHostDisplayName(std::string displayName)
    {
        protocolManager_.setHostDisplayName(std::move(displayName));
    }

    HostSessionView SessionServer::toView() const
    {
        auto hosting = protocolManager_.getHostingSnapshot();
        return {protocolManager_.hostCode(), hosting.listeningPort, std::move(hosting.participants)};
    }

    UserToken SessionServer::issueHostConnectionToken() { return protocolManager_.issueHostConnectionToken(); }
    void SessionServer::add_command(std::string_view name, CommandRequirements requirements, ServerProtocol::CommandCallback callback) { protocolManager_.add_command(name, requirements, std::move(callback)); }
    bool SessionServer::sendEvent(const UserId &userId, std::string_view name, const nlohmann::json &payload) { return protocolManager_.sendEvent(userId, name, payload); }

    std::string SessionServer::getSessionCode() const
    {
        return protocolManager_.getSessionCode();
    }

    void SessionServer::registerUser(UserId userId)
    {
        permissionManager_.registerUser(std::move(userId));
    }

    std::string SessionServer::issueUserToken(const UserId &userId)
    {
        return protocolManager_.issueUserToken(userId);
    }

    ConnectionId SessionServer::registerConnection()
    {
        return protocolManager_.registerConnection();
    }

    std::optional<ConnectionId> SessionServer::bindUser(ConnectionId connectionId, const UserId &userId)
    {
        return protocolManager_.bindUser(connectionId, userId);
    }

    CommandContext SessionServer::makeContext(ConnectionId connectionId) const
    {
        return protocolManager_.makeContext(connectionId);
    }

    bool SessionServer::closeConnection(ConnectionId connectionId)
    {
        return protocolManager_.closeConnection(connectionId);
    }
}
