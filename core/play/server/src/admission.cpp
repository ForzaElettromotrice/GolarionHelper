#include "admission.hpp"
#include "golarion/play/display_name.hpp"
#include "identity_storage.hpp"
#include "user_tokens.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace
{
    using namespace golarion::play;
    using Json = nlohmann::json;

    bool validRequestId(const std::optional<std::string> &requestId)
    {
        return requestId && !requestId->empty() && requestId->size() <= 128 && requestId->find_first_not_of(" \t\r\n\f\v") != std::string::npos
            && std::none_of(requestId->begin(), requestId->end(), [](unsigned char value) { return value < 32 || value == 127; });
    }

    bool validAdmissionPayload(const Json &payload, bool resume)
    {
        const bool hasName = payload.contains("displayName");
        return payload.is_object() && payload.size() == 1u + resume + hasName
            && payload.contains("sessionCode") && payload.at("sessionCode").is_string()
            && (hasName ? payload.at("displayName").is_string() : resume)
            && (!resume || (payload.contains("userToken") && payload.at("userToken").is_string()));
    }

}

namespace golarion::play
{
    detail::ProtocolMessage ServerProtocol::makeRejection(const std::optional<std::string> &requestId, ProtocolErrorCode error)
    {
        std::string_view code;
        std::string_view message;
        switch (error)
        {
            case ProtocolErrorCode::InvalidRequest: code = "INVALID_REQUEST"; message = "Messaggio non valido."; break;
            case ProtocolErrorCode::InvalidSessionCode: code = "INVALID_SESSION_CODE"; message = "Codice della sessione non valido."; break;
            case ProtocolErrorCode::InvalidUserToken: code = "INVALID_USER_TOKEN"; message = "Token utente non valido."; break;
            case ProtocolErrorCode::NotAdmitted: code = "NOT_ADMITTED"; message = "Devi prima entrare nella sessione."; break;
            case ProtocolErrorCode::AlreadyAdmitted: code = "ALREADY_ADMITTED"; message = "Questa connessione è già associata a un utente."; break;
            case ProtocolErrorCode::AdmissionFailed: code = "ADMISSION_FAILED"; message = "Impossibile completare l'ingresso nella sessione."; break;
            case ProtocolErrorCode::UnknownCommand: code = "UNKNOWN_COMMAND"; message = "Comando non riconosciuto."; break;
            case ProtocolErrorCode::Forbidden: code = "FORBIDDEN"; message = "Non hai i permessi per eseguire questo comando."; break;
            case ProtocolErrorCode::CommandFailed: code = "COMMAND_FAILED"; message = "Impossibile completare il comando."; break;
        }
        return {"request.rejected", requestId, Json{{"code", code}, {"message", message}}};
    }

    ServerProtocol::MessageResult ServerProtocol::handleMessage(ConnectionId connectionId, const detail::ProtocolMessage &message)
    {
        const std::lock_guard executionLock(executionMutex_);
        if (!validRequestId(message.requestId)) return {makeRejection(std::nullopt, ProtocolErrorCode::InvalidRequest), true};
        return handleCommand(connectionId, message);
    }

    ServerProtocol::MessageResult ServerProtocol::handleCommand(ConnectionId connectionId, const detail::ProtocolMessage &message)
    {
        const std::lock_guard executionLock(executionMutex_);
        bool closeOnFailure = true;
        try
        {
            const auto context = makeContext(connectionId);
            closeOnFailure = !context.userId.has_value();
            return {makeCommandReply(message.requestId, dispatch(message.type, context, message.payload)), false};
        }
        catch (const ProtocolError &error)
        {
            return {makeRejection(message.requestId, error.code()), closeOnFailure || error.code() == ProtocolErrorCode::NotAdmitted};
        }
        catch (const std::invalid_argument &)
        {
            return {makeRejection(message.requestId, ProtocolErrorCode::InvalidRequest), closeOnFailure};
        }
        catch (const Json::exception &)
        {
            return {makeRejection(message.requestId, ProtocolErrorCode::InvalidRequest), closeOnFailure};
        }
        catch (...)
        {
            return {makeRejection(message.requestId, ProtocolErrorCode::CommandFailed), closeOnFailure};
        }
    }

    void ServerProtocol::registerAdmissionCommands()
    {
        add_command("session.join", Permission::NoAuth, [this](const CommandContext &context, const Json &payload)
        {
            const auto connectionId = requirePendingAdmission(context, payload, false);
            auto name = normalizeDisplayName(payload.at("displayName").get_ref<const std::string &>());
            try
            {
                auto result = makeAdmissionResult(admitNewUser(connectionId, std::move(name)));
                publishSheetLists();
                publishRoomLists();
                return result;
            }
            catch (const ProtocolError &) { throw; }
            catch (...) { throw ProtocolError(ProtocolErrorCode::AdmissionFailed, "cannot create and persist the admitted identity"); }
        });
        add_command("session.resume", Permission::NoAuth, [this](const CommandContext &context, const Json &payload)
        {
            const auto connectionId = requirePendingAdmission(context, payload, true);
            std::optional<std::string> name;
            if (payload.contains("displayName")) name = normalizeDisplayName(payload.at("displayName").get_ref<const std::string &>());
            try
            {
                const auto result = resumeUser(connectionId, payload.at("userToken").get_ref<const std::string &>(), std::move(name));
                if (!result) throw ProtocolError(ProtocolErrorCode::InvalidUserToken, "user token is malformed or unknown");
                publishSheetLists();
                publishRoomLists();
                return makeAdmissionResult(*result);
            }
            catch (const ProtocolError &) { throw; }
            catch (...) { throw ProtocolError(ProtocolErrorCode::AdmissionFailed, "cannot resume the admitted identity"); }
        });
    }

    ConnectionId ServerProtocol::requirePendingAdmission(const CommandContext &context, const Json &payload, bool resume) const
    {
        if (!context.connectionId) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "admission requires a network connection");
        if (context.userId) throw ProtocolError(ProtocolErrorCode::AlreadyAdmitted, "connection already has an admitted identity");
        if (!validAdmissionPayload(payload, resume)) throw ProtocolError(ProtocolErrorCode::InvalidRequest, "invalid admission payload");
        if (!verifySessionCode(payload.at("sessionCode").get_ref<const std::string &>()))
        {
            throw ProtocolError(ProtocolErrorCode::InvalidSessionCode, "session code does not match");
        }
        return *context.connectionId;
    }

    detail::ProtocolMessage ServerProtocol::makeCommandReply(const std::optional<std::string> &requestId, Json result)
    {
        return {"request.accepted", requestId, Json{{"result", std::move(result)}}};
    }

    ServerProtocol::AdmissionResult ServerProtocol::admitNewUser(ConnectionId connectionId, std::string displayName)
    {
        const std::lock_guard executionLock(executionMutex_);
        std::unique_lock identityLock(identityMutex_);
        if (!identityArchivePath_) throw std::logic_error("save or load an identity archive before admitting users");
        std::unique_lock connectionsLock(connectionsMutex_);
        const auto connection = connections_.find(connectionId);
        if (connection == connections_.end() || connection->second.userId) throw std::invalid_argument("admission requires a pending connection");

        const auto users = resources_.invoke<PermissionManager::ToSaveDataSignature>("permissions.toSaveData");
        const auto hostId = resources_.invoke<PermissionManager::GetHostIdSignature>("permissions.getHostId");
        UserId userId;
        for (int attempt = 0; attempt < 32; ++attempt)
        {
            // Generate the public ID independently; never expose the credential as a UserId.
            auto candidate = "user-" + UserToken::generate().value();
            if (activeConnections_.contains(candidate) || std::any_of(users.begin(), users.end(), [&candidate](const auto &user) { return user.userId == candidate; })) continue;
            userId = std::move(candidate);
            break;
        }
        if (userId.empty()) throw std::runtime_error("cannot generate an unused user ID");
        auto candidate = std::make_unique<detail::UserTokens>(*userTokens_);
        AdmissionResult result{userId, permissionsForPreset(PermissionPreset::Player), candidate->issue(userId)};
        const auto tokens = candidate->toSaveData();
        UserId boundUser = userId;
        activeConnections_.emplace(userId, connectionId);
        connection->second.userId = std::move(boundUser);
        try
        {
            resources_.invoke<PermissionManager::RegisterUserWithCommitSignature>("permissions.registerUserWithCommit", userId, [this, &tokens, &hostId](const std::vector<UserPermissionsSaveData> &savedUsers)
            {
                detail::writeIdentityState(*identityArchivePath_, IdentitySaveData{hostId, savedUsers, tokens});
            }, std::move(displayName));
        }
        catch (...)
        {
            connection->second.userId.reset();
            activeConnections_.erase(userId);
            throw;
        }
        userTokens_.swap(candidate);
        connectionsLock.unlock();
        identityLock.unlock();
        publishParticipantsChanged();
        return result;
    }

    std::optional<ServerProtocol::AdmissionResult> ServerProtocol::resumeUser(ConnectionId connectionId, std::string_view token, std::optional<std::string> displayName)
    {
        if (hostConnectionToken_ && token == hostConnectionToken_->value())
        {
            {
                const std::lock_guard lock(connectionsMutex_);
                if (!connections_.at(connectionId).loopback) return std::nullopt;
            }
            const auto host = resources_.invoke<PermissionManager::GetHostIdSignature>("permissions.getHostId");
            AdmissionResult result{host, resources_.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", host), std::nullopt};
            bindUser(connectionId, host, std::nullopt, true);
            hostConnectionToken_.reset();
            return result;
        }
        const auto userId = resolveUserToken(token);
        if (!userId || *userId == resources_.invoke<PermissionManager::GetHostIdSignature>("permissions.getHostId")) return std::nullopt;
        AdmissionResult result{*userId, resources_.invoke<PermissionManager::GetPermissionsSignature>("permissions.getPermissions", *userId), std::nullopt};
        bindUser(connectionId, *userId, std::move(displayName));
        return result;
    }

    Json ServerProtocol::makeAdmissionResult(const AdmissionResult &result)
    {
        Json payload{{"userId", result.userId}, {"permissions", result.permissions.toMask()}};
        if (result.userToken) payload["userToken"] = *result.userToken;
        return payload;
    }
}
