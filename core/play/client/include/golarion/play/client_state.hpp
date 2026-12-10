#pragma once

#include "golarion/play/client_sheet_manager.hpp"
#include "golarion/play/client_room_manager.hpp"
#include "golarion/play/client_audio_manager.hpp"
#include "golarion/play/permission_set.hpp"
#include "golarion/play/participants.hpp"
#include "golarion/play/user_id.hpp"
#include "golarion/play/user_token.hpp"

#include <optional>

namespace golarion::play
{
    enum class SessionEvent { LibraryListUpdated, OpenSheetsUpdated, RoomsUpdated, AudioUpdated, PermissionsUpdated, ParticipantsUpdated, ConnectionUpdated, CommandCompleted };

    enum class ClientConnectionState
    {
        Disconnected,
        Connecting,
        Admitting,
        Connected
    };

    struct ClientConnectionView
    {
        ClientConnectionState state = ClientConnectionState::Disconnected;
        std::optional<UserId> userId = std::nullopt;
    };

    struct ClientAdmission
    {
        UserId userId;
        PermissionSet permissions;
        std::optional<UserToken> userToken = std::nullopt;
    };

    struct ClientSnapshot
    {
        ClientConnectionState state = ClientConnectionState::Disconnected;
        std::optional<UserId> userId = std::nullopt;
        std::optional<PermissionSet> permissions = std::nullopt;
        std::optional<ParticipantsSnapshot> participants = std::nullopt;
        std::shared_ptr<const SessionLibraryList> libraryList = nullptr;
        OpenSheetViews openSheets{};
        std::shared_ptr<const SessionRoomList> roomList;
        std::shared_ptr<const AudioMix> audio;
    };
}
