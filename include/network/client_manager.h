#pragma once

#include "logger/logger.h"
#include <string>
#include <vector>
#include <chrono>
#include <mutex>
#include <memory>
#include <cstdint>

namespace audiostream::network {

enum class ClientState {
    Connecting,
    Connected,
    Streaming,
    TimedOut,
    Disconnecting
};

std::string ClientStateToString(ClientState state);

struct ClientInfo {
    std::string                             ip;
    uint16_t                                port{0};
    uint32_t                                session_id{0};
    ClientState                             state{ClientState::Connecting};
    std::string                             device_name{"Unknown Device"};
    std::chrono::steady_clock::time_point   connection_time;
    std::chrono::steady_clock::time_point   last_heartbeat;
};

class ClientManager {
public:
    explicit ClientManager(std::shared_ptr<logger::Logger> logger);
    ~ClientManager() = default;

    // Add new client or update existing client info
    void AddOrUpdateClient(const std::string& ip, uint16_t port, uint32_t sessionId, const std::string& deviceName);

    // Update state of client
    void SetClientState(const std::string& ip, uint16_t port, ClientState state);

    // Update heartbeat timestamp
    void UpdateHeartbeat(const std::string& ip, uint16_t port);

    // Remove client
    void RemoveClient(const std::string& ip, uint16_t port);

    // Purge or transition clients inactive for > timeoutMs
    void TimeoutInactiveClients(int timeoutMs);

    // Get snapshot of connected clients
    std::vector<ClientInfo> GetClients() const;

    // Get number of active/streaming clients
    size_t GetActiveClientCount() const;

    // Clear all clients
    void Clear();

private:
    std::shared_ptr<logger::Logger> logger_;
    mutable std::mutex              mutex_;
    std::vector<ClientInfo>         clients_;
};

} // namespace audiostream::network
