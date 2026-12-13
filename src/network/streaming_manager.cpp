#include "network/streaming_manager.h"
#include "network/protocol/packet_deserializer.h"
#include "network/protocol/packet_serializer.h"
#include <chrono>
#include <vector>

namespace audiostream::network {

std::string NetworkStateToString(NetworkState state) {
    switch (state) {
        case NetworkState::Idle:     return "Idle";
        case NetworkState::Starting: return "Starting";
        case NetworkState::Running:  return "Running";
        case NetworkState::Stopping: return "Stopping";
        case NetworkState::Error:    return "Error";
        default:                     return "Unknown";
    }
}

StreamingManager::StreamingManager(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    socket_         = std::make_shared<UdpSocket>(logger_);
    client_manager_ = std::make_shared<ClientManager>(logger_);
    stats_          = std::make_shared<NetworkStatistics>();
    tcp_usb_server_ = std::make_shared<TcpUsbServer>(logger_, stats_);
    usb_bridge_     = std::make_shared<UsbDeviceBridge>(logger_);
    packet_sender_  = std::make_shared<PacketSender>(logger_, socket_, client_manager_, stats_);
}

StreamingManager::~StreamingManager() {
    Shutdown();
}

void StreamingManager::SetUsbDeviceBridge(std::shared_ptr<UsbDeviceBridge> bridge) {
    if (bridge) {
        usb_bridge_ = std::move(bridge);
    }
}

bool StreamingManager::Initialize(const core::NetworkConfig& config,
                                  const core::UsbConfig&     usbConfig,
                                  const std::string&         serverName) {
    config_      = config;
    usb_config_  = usbConfig;
    server_name_ = serverName.empty() ? "AudioStream Server" : serverName;
    state_.store(NetworkState::Idle);

    if (usb_bridge_) {
        usb_bridge_->Initialize(usb_config_);
    }

    if (logger_) {
        if (usb_config_.transport_mode == "usb") {
            logger_->Info("[StreamingManager] Initialized in USB-Only mode (network/LAN UDP server disabled; ADB USB port " +
                          std::to_string(usb_config_.port) + ").");
        } else if (usb_config_.transport_mode == "udp") {
            logger_->Info("[StreamingManager] Initialized in UDP-Only mode on port " + std::to_string(config.port));
        } else {
            logger_->Info("[StreamingManager] Initialized with UDP port " + std::to_string(config.port) +
                          " and USB Direct TCP port " + std::to_string(usb_config_.port));
        }
    }
    return true;
}

bool StreamingManager::Start(std::shared_ptr<audio::encoder::PacketQueue> packetQueue) {
    if (running_.load()) return true;

    state_.store(NetworkState::Starting);

    const bool useUdp = (usb_config_.transport_mode != "usb");
    const bool useUsb = (usb_config_.transport_mode == "usb") ||
                        (usb_config_.transport_mode == "both" && usb_config_.enabled);

    if (useUdp) {
        if (!socket_->Initialize(static_cast<uint16_t>(config_.port), config_.bind_address)) {
            state_.store(NetworkState::Error);
            if (logger_) logger_->Error("[StreamingManager] UDP socket initialization failed.");
            return false;
        }
    } else if (socket_) {
        socket_->Close();
    }

    if (useUsb && tcp_usb_server_) {
        // In USB-only mode, bind strictly to 127.0.0.1 for ADB USB reverse tunneling (not 0.0.0.0 LAN)
        const std::string usbBind = (usb_config_.transport_mode == "usb") ? "127.0.0.1" : config_.bind_address;
        if (!tcp_usb_server_->Initialize(static_cast<uint16_t>(usb_config_.port), server_name_, usbBind)) {
            if (useUdp) {
                if (logger_) {
                    logger_->Warn("[StreamingManager] Failed to start USB Direct TCP listener on port " +
                                  std::to_string(usb_config_.port) + "; continuing with UDP only.");
                }
            } else {
                state_.store(NetworkState::Error);
                if (logger_) {
                    logger_->Error("[StreamingManager] Failed to start USB Direct listener on port " +
                                   std::to_string(usb_config_.port));
                }
                return false;
            }
        } else if (usb_bridge_) {
            usb_bridge_->SetStreamingActive(true);
        }
    }

    active_packet_queue_ = packetQueue;
    running_.store(true);
    if (stats_) stats_->Reset();

    try {
        sender_thread_      = std::thread(&StreamingManager::SenderThreadLoop, this, packetQueue);
        receiver_thread_    = std::thread(&StreamingManager::ReceiverThreadLoop, this);
        maintenance_thread_ = std::thread(&StreamingManager::MaintenanceThreadLoop, this);

        state_.store(NetworkState::Running);
        if (logger_) {
            if (!useUdp) {
                logger_->Info("[StreamingManager] USB Direct streaming started (no LAN/network server running).");
            } else {
                logger_->Info("[StreamingManager] Streaming manager started cleanly on port " + std::to_string(config_.port));
            }
        }
        return true;
    } catch (const std::exception& ex) {
        running_.store(false);
        state_.store(NetworkState::Error);
        if (logger_) logger_->Error(std::string("[StreamingManager] Exception starting worker threads: ") + ex.what());
        return false;
    }
}

void StreamingManager::Stop() {
    if (!running_.load()) return;

    state_.store(NetworkState::Stopping);
    running_.store(false);
    if (active_packet_queue_) active_packet_queue_->Wake();

    if (sender_thread_.joinable()) sender_thread_.join();
    if (receiver_thread_.joinable()) receiver_thread_.join();
    if (maintenance_thread_.joinable()) maintenance_thread_.join();

    if (socket_) socket_->Close();
    if (tcp_usb_server_) tcp_usb_server_->Close();
    if (usb_bridge_) usb_bridge_->SetStreamingActive(false);
    if (client_manager_) client_manager_->Clear();
    active_packet_queue_.reset();

    state_.store(NetworkState::Idle);
    if (logger_) logger_->Info("[StreamingManager] Streaming manager stopped cleanly.");
}

void StreamingManager::Shutdown() {
    Stop();
}

NetworkState StreamingManager::GetState() const {
    return state_.load(std::memory_order_relaxed);
}

std::shared_ptr<NetworkStatistics> StreamingManager::GetStatistics() const {
    return stats_;
}

std::shared_ptr<ClientManager> StreamingManager::GetClientManager() const {
    return client_manager_;
}

std::string StreamingManager::GetServerIPAddress() const {
    auto ips = UdpSocket::GetLocalIPAddresses();
    return ips.empty() ? "127.0.0.1" : ips.front();
}

uint16_t StreamingManager::GetPort() const {
    return socket_ ? socket_->GetBoundPort() : static_cast<uint16_t>(config_.port);
}

uint16_t StreamingManager::GetUsbPort() const {
    return (tcp_usb_server_ && tcp_usb_server_->IsOpen())
        ? tcp_usb_server_->GetBoundPort()
        : static_cast<uint16_t>(usb_config_.port);
}

size_t StreamingManager::GetUsbClientCount() const {
    return tcp_usb_server_ ? tcp_usb_server_->GetClientCount() : 0;
}

std::string StreamingManager::GetUsbStatusSummary() const {
    if (!usb_config_.enabled) return "Disabled";
    size_t usbClients = GetUsbClientCount();
    std::string bridgeSummary = usb_bridge_ ? usb_bridge_->GetStatusSummary() : "Ready";
    if (usbClients > 0) {
        return bridgeSummary + " [" + std::to_string(usbClients) + " active]";
    }
    return bridgeSummary;
}

void StreamingManager::SenderThreadLoop(std::shared_ptr<audio::encoder::PacketQueue> packetQueue) {
    while (running_.load(std::memory_order_relaxed)) {
        if (!packet_sender_->SendNextPacket(packetQueue, tcp_usb_server_.get())) {
            if (packetQueue) {
                packetQueue->WaitForData(std::chrono::milliseconds(5));
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
    }
}

void StreamingManager::ReceiverThreadLoop() {
    std::vector<uint8_t> buffer(4096);
    std::string senderIp;
    uint16_t senderPort = 0;

    while (running_.load(std::memory_order_relaxed)) {
        bool hadUdp = false;
        if (socket_ && socket_->IsOpen()) {
            int bytesRead = socket_->ReceiveFrom(senderIp, senderPort, buffer.data(), buffer.size());
            if (bytesRead > 0) {
                hadUdp = true;
                HandleIncomingPacket(senderIp, senderPort, buffer.data(), static_cast<size_t>(bytesRead));
            }
        }

        bool hadTcp = (tcp_usb_server_ && tcp_usb_server_->IsOpen()) ? tcp_usb_server_->Poll() : false;

        if (!hadUdp && !hadTcp) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void StreamingManager::MaintenanceThreadLoop() {
    auto lastTime = std::chrono::steady_clock::now();

    while (running_.load(std::memory_order_relaxed)) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        if (!running_.load(std::memory_order_relaxed)) break;

        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = now - lastTime;
        lastTime = now;

        size_t udpClients = 0;
        if (client_manager_ && socket_ && socket_->IsOpen()) {
            client_manager_->TimeoutInactiveClients(config_.heartbeat_timeout_ms);
            udpClients = client_manager_->GetActiveClientCount();
        }
        size_t usbClients = GetUsbClientCount();
        if (stats_) {
            stats_->SetConnectedClients(udpClients + usbClients);
            stats_->UpdateRates(elapsed.count());
        }
    }
}

void StreamingManager::HandleIncomingPacket(const std::string& senderIp, uint16_t senderPort, const uint8_t* data, size_t size) {
    protocol::PacketHeader hdr;
    std::vector<uint8_t> payload;

    if (!protocol::PacketDeserializer::Deserialize(data, size, hdr, payload)) {
        return; // Invalid wire packet format
    }

    switch (hdr.type) {
        case protocol::PacketType::DiscoverServer: {
            // Respond to discovery request with SERVER_INFO packet
            protocol::PacketHeader responseHdr;
            responseHdr.magic        = protocol::STREAM_MAGIC;
            responseHdr.version      = protocol::STREAM_VERSION;
            responseHdr.type         = protocol::PacketType::ServerInfo;
            responseHdr.sequence     = 0;
            responseHdr.timestamp    = hdr.timestamp;

            std::vector<uint8_t> namePayload(server_name_.begin(), server_name_.end());
            responseHdr.payload_size = static_cast<uint16_t>(namePayload.size());

            auto wireResp = protocol::PacketSerializer::Serialize(responseHdr, namePayload);
            socket_->SendTo(senderIp, senderPort, wireResp.data(), wireResp.size());
            break;
        }

        case protocol::PacketType::Hello: {
            if (config_.max_clients > 0 &&
                static_cast<int>(client_manager_->GetActiveClientCount()) >= config_.max_clients) {
                if (logger_) {
                    logger_->Warn("[StreamingManager] Rejected Hello from " + senderIp + ":" +
                                  std::to_string(senderPort) + " (max_clients=" +
                                  std::to_string(config_.max_clients) + " reached).");
                }
                break;
            }
            std::string devName(payload.begin(), payload.end());
            uint32_t sessionId = hdr.session_id > 0 ? hdr.session_id : 1001;
            client_manager_->AddOrUpdateClient(senderIp, senderPort, sessionId, devName);

            // Respond with ServerInfo ACK
            protocol::PacketHeader responseHdr;
            responseHdr.magic        = protocol::STREAM_MAGIC;
            responseHdr.version      = protocol::STREAM_VERSION;
            responseHdr.type         = protocol::PacketType::ServerInfo;
            responseHdr.session_id   = sessionId;
            responseHdr.sequence     = 0;
            responseHdr.timestamp    = hdr.timestamp;

            std::vector<uint8_t> namePayload(server_name_.begin(), server_name_.end());
            responseHdr.payload_size = static_cast<uint16_t>(namePayload.size());

            auto wireResp = protocol::PacketSerializer::Serialize(responseHdr, namePayload);
            socket_->SendTo(senderIp, senderPort, wireResp.data(), wireResp.size());
            break;
        }

        case protocol::PacketType::Heartbeat: {
            client_manager_->UpdateHeartbeat(senderIp, senderPort);
            break;
        }

        case protocol::PacketType::Disconnect: {
            client_manager_->RemoveClient(senderIp, senderPort);
            break;
        }

        default:
            break;
    }
}

} // namespace audiostream::network
