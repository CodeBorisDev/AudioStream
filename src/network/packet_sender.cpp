#include "network/packet_sender.h"
#include "network/protocol/packet_serializer.h"

namespace audiostream::network {

PacketSender::PacketSender(std::shared_ptr<logger::Logger>        logger,
                           std::shared_ptr<UdpSocket>             socket,
                           std::shared_ptr<ClientManager>         clientManager,
                           std::shared_ptr<NetworkStatistics>     stats)
    : logger_(std::move(logger)),
      socket_(std::move(socket)),
      client_manager_(std::move(clientManager)),
      stats_(std::move(stats)) {}

bool PacketSender::SendNextPacket(std::shared_ptr<audio::encoder::PacketQueue> packetQueue) {
    if (!packetQueue || !socket_ || !client_manager_) return false;

    audio::encoder::EncodedPacket encPacket;
    if (!packetQueue->Pop(encPacket)) {
        return false; // Queue empty
    }

    auto clients = client_manager_->GetClients();
    if (clients.empty()) {
        return true; // Packet popped, but no clients connected to send to
    }

    // Build protocol header
    protocol::PacketHeader hdr;
    hdr.magic        = protocol::STREAM_MAGIC;
    hdr.version      = protocol::STREAM_VERSION;
    hdr.flags        = 0;
    hdr.type         = protocol::PacketType::Audio;
    hdr.sequence     = encPacket.header.sequence;
    hdr.timestamp    = encPacket.header.timestamp;
    hdr.payload_size = static_cast<uint16_t>(encPacket.payload.size());

    // Serialize packet to Big Endian wire format
    std::vector<uint8_t> wireData = protocol::PacketSerializer::Serialize(hdr, encPacket.payload);

    bool dispatched = false;
    for (const auto& client : clients) {
        if (client.state == ClientState::Streaming || client.state == ClientState::Connected) {
            hdr.session_id = client.session_id; // Set target client session ID
            if (socket_->SendTo(client.ip, client.port, wireData.data(), wireData.size())) {
                dispatched = true;

                auto now = std::chrono::steady_clock::now();
                if (last_send_time_.time_since_epoch().count() > 0) {
                    double deltaMs = std::chrono::duration<double, std::milli>(now - last_send_time_).count();
                    if (deltaMs > 30.0 && logger_) {
                        logger_->Warn("[Packet Sender] INTER-PACKET SEND SPIKE: " + std::to_string(deltaMs) + " ms!");
                    }
                }
                last_send_time_ = now;

                if (stats_) {
                    stats_->IncrementPacketsSent();
                    stats_->IncrementBytesSent(wireData.size());
                }
            } else {
                if (stats_) stats_->IncrementDroppedPackets();
            }
        }
    }

    return dispatched;
}

} // namespace audiostream::network
