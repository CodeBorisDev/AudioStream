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
    packet_sender_  = std::make_shared<PacketSender>(logger_, socket_, client_manager_, stats_);
}

StreamingManager::~StreamingManager() {
    Shutdown();
}

bool StreamingManager::Initialize(const core::NetworkConfig& config) {
    config_ = config;
    state_.store(NetworkState::Idle);

    if (logger_) {
        logger_->Info("[StreamingManager] Initialized with port " + std::to_string(config.port));
    }
    return true;
}

bool StreamingManager::Start(std::shared_ptr<audio::encoder::PacketQueue> packetQueue) {
    if (running_.load()) return true;

    state_.store(NetworkState::Starting);

    if (!socket_->Initialize(static_cast<uint16_t>(config_.port), config_.bind_address)) {
        state_.store(NetworkState::Error);
        if (logger_) logger_->Error("[StreamingManager] Socket initialization failed.");
        return false;
    }

    running_.store(true);
    if (stats_) stats_->Reset();

    try {
        sender_thread_      = std::thread(&StreamingManager::SenderThreadLoop, this, packetQueue);
        receiver_thread_    = std::thread(&StreamingManager::ReceiverThreadLoop, this);
        maintenance_thread_ = std::thread(&StreamingManager::MaintenanceThreadLoop, this);

        state_.store(NetworkState::Running);
        if (logger_) logger_->Info("[StreamingManager] Streaming network manager started cleanly on port " + std::to_string(config_.port));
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

    if (sender_thread_.joinable()) sender_thread_.join();
    if (receiver_thread_.joinable()) receiver_thread_.join();
    if (maintenance_thread_.joinable()) maintenance_thread_.join();

    if (socket_) socket_->Close();
    if (client_manager_) client_manager_->Clear();

    state_.store(NetworkState::Idle);
    if (logger_) logger_->Info("[StreamingManager] Streaming network manager stopped cleanly.");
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

void StreamingManager::SenderThreadLoop(std::shared_ptr<audio::encoder::PacketQueue> packetQueue) {
    while (running_.load(std::memory_order_relaxed)) {
        if (!packet_sender_->SendNextPacket(packetQueue)) {
            std::this_thread::yield();
        }
    }
}

void StreamingManager::ReceiverThreadLoop() {
    std::vector<uint8_t> buffer(4096);
    std::string senderIp;
    uint16_t senderPort = 0;

    while (running_.load(std::memory_order_relaxed)) {
        int bytesRead = socket_->ReceiveFrom(senderIp, senderPort, buffer.data(), buffer.size());
        if (bytesRead > 0) {
            HandleIncomingPacket(senderIp, senderPort, buffer.data(), static_cast<size_t>(bytesRead));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void StreamingManager::MaintenanceThreadLoop() {
    auto lastTime = std::chrono::steady_clock::now();

    while (running_.load(std::memory_order_relaxed)) {
        std::this_thread::sleep_for(std::chrono::seconds(1));

        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = now - lastTime;
        lastTime = now;

        if (client_manager_) {
            client_manager_->TimeoutInactiveClients(config_.heartbeat_timeout_ms);
            size_t activeClients = client_manager_->GetActiveClientCount();
            if (stats_) {
                stats_->SetConnectedClients(activeClients);
                stats_->UpdateRates(elapsed.count());
            }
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

            std::string serverName = "AudioStream Server";
            std::vector<uint8_t> namePayload(serverName.begin(), serverName.end());
            responseHdr.payload_size = static_cast<uint16_t>(namePayload.size());

            auto wireResp = protocol::PacketSerializer::Serialize(responseHdr, namePayload);
            socket_->SendTo(senderIp, senderPort, wireResp.data(), wireResp.size());
            break;
        }

        case protocol::PacketType::Hello: {
            std::string devName(payload.begin(), payload.end());
            uint32_t sessionId = hdr.session_id > 0 ? hdr.session_id : 1001;
            client_manager_->AddOrUpdateClient(senderIp, senderPort, sessionId, devName);

            // Respond with ServerInfo ACK
            protocol::PacketHeader responseHdr;
            responseHdr.magic        = protocol::STREAM_MAGIC;
            responseHdr.version      = protocol::STREAM_VERSION;
            responseHdr.type         = protocol::PacketType::ServerInfo;
            responseHdr.sequence     = 0;
            responseHdr.timestamp    = hdr.timestamp;

            std::string serverName = "AudioStream Server";
            std::vector<uint8_t> namePayload(serverName.begin(), serverName.end());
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
