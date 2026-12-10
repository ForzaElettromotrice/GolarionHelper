#pragma once

#include "golarion/play/client_protocol.hpp"

#include <future>
#include <memory>
#include <optional>
#include <string>

namespace golarion::play
{
    class ClientProtocol::ClientConnection final
    {
    public:
        ClientConnection(ClientProtocol &owner, ConnectionId connectionId, std::string ip, std::uint16_t port, SessionCode code, std::optional<UserToken> token, std::optional<std::string> displayName, std::string requestId);
        ~ClientConnection();
        ClientConnection(const ClientConnection &) = delete;
        ClientConnection &operator=(const ClientConnection &) = delete;

        std::future<ClientAdmission> takeResult();
        void start();
        ClientSnapshot snapshot() const;
        std::shared_ptr<const SessionLibraryList> libraryListView() const;
        OpenSheetViews openSheetsView() const;
        std::shared_ptr<const SessionRoomList> roomListView() const;
        std::shared_ptr<const AudioMix> audioView() const;
        void updateOpenSheet(const nlohmann::json &payload);
        ClientConnectionView connectionView() const;
        std::optional<PermissionSet> permissionsView() const;
        std::optional<ParticipantsSnapshot> participantsView() const;
        bool acceptsContext(const CommandContext &context) const;
        void updateLibraryList(const nlohmann::json &payload);
        void updateAudio(const nlohmann::json &payload);
        void updateRoomList(const nlohmann::json &payload);
        void updatePermissions(PermissionSet permissions);
        void updateParticipants(ParticipantsSnapshot participants);
        std::future<nlohmann::json> enqueueCommand(std::string name, nlohmann::json payload, std::string requestId);
        void stop();

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
}
