#pragma once

#include "audio/encoder/packet_queue.h"
#include "network/udp_socket.h"
#include "network/client_manager.h"
#include "network/packet_sender.h"
#include "network/network_statistics.h"
#include "network/tcp_usb_server.h"
#include "network/usb_device_bridge.h"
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

    // Initialize network subsystem with UDP + optional USB Direct configuration
    bool Initialize(const core::NetworkConfig& config,
                    const core::UsbConfig&     usbConfig = core::UsbConfig{"udp", false, 5000, false, "auto"},
                    const std::string&         serverName = "AudioStream Server");

    // Share an external always-on UsbDeviceBridge owned by AudioEngine
    void SetUsbDeviceBridge(std::shared_ptr<UsbDeviceBridge> bridge);

    // Start transport threads according to usbConfig.transport_mode ("usb", "udp", "both")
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

    // USB Direct streaming status
    std::string GetTransportMode() const { return usb_config_.transport_mode; }
    bool        IsUsbEnabled() const { return usb_config_.transport_mode != "udp" && usb_config_.enabled; }
    bool        IsUdpEnabled() const { return usb_config_.transport_mode != "usb"; }
    uint16_t    GetUsbPort() const;
    size_t      GetUsbClientCount() const;
    std::string GetUsbStatusSummary() const;
    std::shared_ptr<UsbDeviceBridge> GetUsbBridge() const { return usb_bridge_; }

private:
    void SenderThreadLoop(std::shared_ptr<audio::encoder::PacketQueue> packetQueue);
    void ReceiverThreadLoop();
    void MaintenanceThreadLoop();

    void HandleIncomingPacket(const std::string& senderIp, uint16_t senderPort, const uint8_t* data, size_t size);

    std::shared_ptr<logger::Logger>      logger_;
    std::shared_ptr<UdpSocket>           socket_;
    std::shared_ptr<TcpUsbServer>        tcp_usb_server_;
    std::shared_ptr<UsbDeviceBridge>     usb_bridge_;
    std::shared_ptr<ClientManager>       client_manager_;
    std::shared_ptr<PacketSender>        packet_sender_;
    std::shared_ptr<NetworkStatistics>   stats_;
    std::shared_ptr<audio::encoder::PacketQueue> active_packet_queue_;

    core::NetworkConfig                  config_;
    core::UsbConfig                      usb_config_{"udp", false, 5000, false, "auto"};
    std::string                          server_name_{"AudioStream Server"};
    std::atomic<NetworkState>            state_{NetworkState::Idle};
    std::atomic<bool>                    running_{false};

    std::thread                          sender_thread_;
    std::thread                          receiver_thread_;
    std::thread                          maintenance_thread_;
};

} // namespace audiostream::network
