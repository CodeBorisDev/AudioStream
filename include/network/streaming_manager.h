#pragma once

#include "audio/encoder/packet_queue.h"
#include "network/udp_socket.h"
#include "network/client_manager.h"
#include "network/packet_sender.h"
#include "network/network_statistics.h"
#include "core/types.h"
#include "logger/logger.h"
#include <thread>
#include <atomic>
#include <memory>
#include <string>

namespace audiostream::network {

enum class NetworkState {
    Idle,
    Starting,
    Running,
    Stopping,
    Error
};

std::string NetworkStateToString(NetworkState state);

class StreamingManager {
public:
    StreamingManager(std::shared_ptr<logger::Logger> logger);
    ~StreamingManager();

    // Initialize network subsystem with configuration
    bool Initialize(const core::NetworkConfig& config);

    // Start network server threads (Sender, Receiver, Heartbeat)
    bool Start(std::shared_ptr<audio::encoder::PacketQueue> packetQueue);

    // Stop network server threads
    void Stop();

    // Shutdown network subsystem
    void Shutdown();

    // Getters for status & diagnostics
    NetworkState                       GetState() const;
    std::shared_ptr<NetworkStatistics> GetStatistics() const;
    std::shared_ptr<ClientManager>     GetClientManager() const;
    std::string                        GetServerIPAddress() const;
    uint16_t                           GetPort() const;

private:
    void SenderThreadLoop(std::shared_ptr<audio::encoder::PacketQueue> packetQueue);
    void ReceiverThreadLoop();
    void MaintenanceThreadLoop();

    void HandleIncomingPacket(const std::string& senderIp, uint16_t senderPort, const uint8_t* data, size_t size);

    std::shared_ptr<logger::Logger>    logger_;
    std::shared_ptr<UdpSocket>         socket_;
    std::shared_ptr<ClientManager>     client_manager_;
    std::shared_ptr<PacketSender>      packet_sender_;
    std::shared_ptr<NetworkStatistics> stats_;

    core::NetworkConfig                config_;
    std::atomic<NetworkState>          state_{NetworkState::Idle};
    std::atomic<bool>                  running_{false};

    std::thread                        sender_thread_;
    std::thread                        receiver_thread_;
    std::thread                        maintenance_thread_;
};

} // namespace audiostream::network
