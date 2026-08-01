#include "network/client_manager.h"
#include <algorithm>

namespace audiostream::network {

std::string ClientStateToString(ClientState state) {
    switch (state) {
        case ClientState::Connecting:    return "Connecting";
        case ClientState::Connected:     return "Connected";
        case ClientState::Streaming:     return "Streaming";
        case ClientState::TimedOut:      return "TimedOut";
        case ClientState::Disconnecting: return "Disconnecting";
        default:                         return "Unknown";
    }
}

ClientManager::ClientManager(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {}

void ClientManager::AddOrUpdateClient(const std::string& ip, uint16_t port, uint32_t sessionId, const std::string& deviceName) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto now = std::chrono::steady_clock::now();

    for (auto& c : clients_) {
        if (c.ip == ip && c.port == port) {
            c.session_id     = sessionId;
            c.last_heartbeat = now;
            c.state          = ClientState::Streaming;
            if (!deviceName.empty()) c.device_name = deviceName;
            return;
        }
    }

    ClientInfo newClient;
    newClient.ip              = ip;
    newClient.port            = port;
    newClient.session_id      = sessionId;
    newClient.state           = ClientState::Streaming;
    newClient.device_name     = deviceName.empty() ? "Remote Device" : deviceName;
    newClient.connection_time = now;
    newClient.last_heartbeat   = now;

    clients_.push_back(newClient);
    if (logger_) {
        logger_->Info("[ClientManager] New client connected & streaming: " + ip + ":" + std::to_string(port) + " (" + newClient.device_name + ")");
    }
}

void ClientManager::SetClientState(const std::string& ip, uint16_t port, ClientState state) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& c : clients_) {
        if (c.ip == ip && c.port == port) {
            c.state = state;
            return;
        }
    }
}

void ClientManager::UpdateHeartbeat(const std::string& ip, uint16_t port) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto now = std::chrono::steady_clock::now();
    for (auto& c : clients_) {
        if (c.ip == ip && c.port == port) {
            c.last_heartbeat = now;
            if (c.state == ClientState::TimedOut) {
                c.state = ClientState::Streaming;
            }
            return;
        }
    }
}

void ClientManager::RemoveClient(const std::string& ip, uint16_t port) {
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.erase(std::remove_if(clients_.begin(), clients_.end(),
        [&](const ClientInfo& c) {
            return c.ip == ip && c.port == port;
        }), clients_.end());
    if (logger_) {
        logger_->Info("[ClientManager] Client disconnected: " + ip + ":" + std::to_string(port));
    }
}

void ClientManager::TimeoutInactiveClients(int timeoutMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto now = std::chrono::steady_clock::now();

    for (auto it = clients_.begin(); it != clients_.end(); ) {
        auto diffMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - it->last_heartbeat).count();
        if (diffMs > timeoutMs) {
            if (logger_) {
                logger_->Warn("[ClientManager] Client timed out: " + it->ip + ":" + std::to_string(it->port) + " (inactive for " + std::to_string(diffMs) + "ms)");
            }
            it = clients_.erase(it);
        } else {
            ++it;
        }
    }
}

std::vector<ClientInfo> ClientManager::GetClients() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return clients_;
}

size_t ClientManager::GetActiveClientCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    size_t count = 0;
    for (const auto& c : clients_) {
        if (c.state == ClientState::Streaming || c.state == ClientState::Connected) {
            count++;
        }
    }
    return count;
}

void ClientManager::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.clear();
}

} // namespace audiostream::network
