#include "golarion/play/session_client.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace golarion::play
{
    SessionClient::SessionClient() : protocolManager_(resourceManager_, [this](SessionEvent event) { notifySubscribers(event); }) {}

    SessionClient::SubscriptionId SessionClient::subscribe(Subscriber callback)
    {
        if (!callback) throw std::invalid_argument("subscription callback is empty");
        const std::lock_guard lock(subscriptionsMutex_);
        if (nextSubscriptionId_ == 0) throw std::overflow_error("subscription IDs exhausted");
        const auto id = nextSubscriptionId_++;
        subscriptions_.emplace(id, std::make_shared<const Subscriber>(std::move(callback)));
        return id;
    }

    bool SessionClient::unsubscribe(SubscriptionId id)
    {
        decltype(subscriptions_)::node_type removed;
        {
            const std::lock_guard lock(subscriptionsMutex_);
            removed = subscriptions_.extract(id);
        }
        return !removed.empty();
    }

    void SessionClient::notifySubscribers(SessionEvent event)
    {
        std::vector<std::shared_ptr<const Subscriber>> subscribers;
        {
            const std::lock_guard lock(subscriptionsMutex_);
            subscribers.reserve(subscriptions_.size());
            for (const auto &[id, callback] : subscriptions_) subscribers.push_back(callback);
        }
        for (const auto &callback : subscribers)
        {
            try { (*callback)(event); }
            catch (...) { /* An observer must not interrupt delivery or disconnect the client. */ }
        }
    }

    std::future<ClientAdmission> SessionClient::joinSession(std::string ip, std::uint16_t port, SessionCode code, std::string displayName)
    {
        return protocolManager_.joinSession(std::move(ip), port, std::move(code), std::move(displayName));
    }

    std::future<ClientAdmission> SessionClient::resumeSession(std::string ip, std::uint16_t port, SessionCode code, UserToken token, std::optional<std::string> displayName)
    {
        return protocolManager_.resumeSession(std::move(ip), port, std::move(code), std::move(token), std::move(displayName));
    }

    void SessionClient::disconnectFromHost() { protocolManager_.disconnectFromHost(); }
    ClientSnapshot SessionClient::getClientState() const { return protocolManager_.getClientState(); }

    ClientSnapshot SessionClient::toView() const
    {
        return getClientState();
    }

    std::future<nlohmann::json> SessionClient::sendCommand(std::string name, nlohmann::json payload) { return protocolManager_.sendCommand(std::move(name), std::move(payload)); }
    void SessionClient::on_event(std::string_view name, ClientProtocol::EventCallback callback) { protocolManager_.on_event(name, std::move(callback)); }
}
