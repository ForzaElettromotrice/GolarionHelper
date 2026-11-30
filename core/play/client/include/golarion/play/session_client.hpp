#pragma once

#include "golarion/play/client_protocol.hpp"
#include "golarion/play/resource_manager.hpp"

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace golarion::play
{
    enum class SessionSection { Sheets, Connection, Permissions, Participants };

    class SessionClient final
    {
    public:
        using SubscriptionId = std::uint64_t;
        using Subscriber = std::function<void(SessionEvent)>;

        SessionClient();
        [[nodiscard]] SubscriptionId subscribe(Subscriber callback);
        bool unsubscribe(SubscriptionId id);

        std::future<ClientAdmission> joinSession(std::string ip, std::uint16_t port, SessionCode code, std::string displayName = "Giocatore");
        std::future<ClientAdmission> resumeSession(std::string ip, std::uint16_t port, SessionCode code, UserToken token, std::optional<std::string> displayName = std::nullopt);
        void disconnectFromHost();
        ClientSnapshot getClientState() const;
        ClientSnapshot toView() const;
        template<SessionSection Section>
        auto toView() const;

        std::future<nlohmann::json> sendCommand(std::string name, nlohmann::json payload);
        void on_event(std::string_view name, ClientProtocol::EventCallback callback);

    private:
        void notifySubscribers(SessionEvent event);
        std::mutex subscriptionsMutex_;
        std::map<SubscriptionId, std::shared_ptr<const Subscriber>> subscriptions_;
        SubscriptionId nextSubscriptionId_ = 1;
        ResourceManager resourceManager_;
        ClientProtocol protocolManager_;
    };

    template<>
    inline auto SessionClient::toView<SessionSection::Sheets>() const
    {
        return protocolManager_.sheetListView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Connection>() const
    {
        return protocolManager_.connectionView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Permissions>() const
    {
        return protocolManager_.permissionsView();
    }

    template<>
    inline auto SessionClient::toView<SessionSection::Participants>() const
    {
        return protocolManager_.participantsView();
    }
}
