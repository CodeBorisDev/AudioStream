#pragma once

#include "logger/logger.h"
#include "network/network_statistics.h"
#include "network/protocol/packet_header.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace audiostream::network {

struct TcpUsbClient {
    uint64_t             socket_handle{~0ULL};
    std::string          ip;
    uint16_t             port{0};
    uint32_t             session_id{0};
    std::string          device_name{"USB Client"};
    bool                 handshaked{false};
    std::vector<uint8_t> rx_buffer;
};

class TcpUsbServer {
public:
    explicit TcpUsbServer(std::shared_ptr<logger::Logger> logger,
                          std::shared_ptr<NetworkStatistics> stats = nullptr);
    ~TcpUsbServer();

    TcpUsbServer(const TcpUsbServer&) = delete;
    TcpUsbServer& operator=(const TcpUsbServer&) = delete;

    // Bind and listen on TCP port (e.g. 0.0.0.0:5000 for both adb reverse 127.0.0.1 and USB Tether)
    bool Initialize(uint16_t port, const std::string& serverName, const std::string& bindAddress = "0.0.0.0");
    void Close();

    // Accept new USB/TCP clients and process incoming control packets (Hello, DiscoverServer, Heartbeat, Disconnect)
    // Returns true if any socket activity occurred.
    bool Poll();

    // Broadcast serialized 23-byte-header + payload audio packet to all connected USB/TCP clients.
    // Patches each client's session_id into bytes 5..8 of wireDataCopy.
    size_t BroadcastAudioPacket(const std::vector<uint8_t>& wireData);

    bool     IsOpen() const { return is_open_; }
    uint16_t GetBoundPort() const { return bound_port_; }
    size_t   GetClientCount() const;
    void     SetServerName(const std::string& name);

private:
    void AcceptPendingClients();
    bool SendAll(uint64_t sockHandle, const uint8_t* data, size_t size);
    void ProcessClientBuffer(TcpUsbClient& client, bool& shouldRemove);

    std::shared_ptr<logger::Logger>    logger_;
    std::shared_ptr<NetworkStatistics> stats_;

    uint64_t                  listen_socket_{~0ULL};
    uint16_t                  bound_port_{0};
    bool                      is_open_{false};
    bool                      wsa_initialized_{false};
    std::string               server_name_{"AudioStream Server"};
    uint32_t                  next_session_id_{2001};

    mutable std::mutex        clients_mutex_;
    std::vector<TcpUsbClient> clients_;
};

} // namespace audiostream::network
