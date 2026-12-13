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

bool PacketSender::SendNextPacket(std::shared_ptr<audio::encoder::PacketQueue> packetQueue,
                                  TcpUsbServer* usbServer) {
    if (!packetQueue || !socket_ || !client_manager_) return false;

    audio::encoder::EncodedPacket encPacket;
    if (!packetQueue->Pop(encPacket)) {
        return false; // Queue empty
    }

    auto clients = (socket_ && socket_->IsOpen()) ? client_manager_->GetClients() : std::vector<ClientInfo>{};
    bool hasUsbClients = (usbServer && usbServer->IsOpen() && usbServer->GetClientCount() > 0);
    if (clients.empty() && !hasUsbClients) {
        return true; // Packet popped, but no UDP or USB clients connected
    }

    // Build protocol header
    protocol::PacketHeader hdr;
    hdr.magic        = protocol::STREAM_MAGIC;
    hdr.version      = protocol::STREAM_VERSION;
    hdr.flags        = encPacket.header.silent ? 0x01 : 0x00;
    hdr.type         = protocol::PacketType::Audio;
    hdr.session_id   = 0;
    hdr.sequence     = encPacket.header.sequence;
    hdr.timestamp    = encPacket.header.timestamp;
    hdr.payload_size = static_cast<uint16_t>(encPacket.payload.size());

    // Serialize packet to Big Endian wire format once
    std::vector<uint8_t> wireData = protocol::PacketSerializer::Serialize(hdr, encPacket.payload);

    bool dispatched = false;
    for (const auto& client : clients) {
        if (client.state == ClientState::Streaming || client.state == ClientState::Connected) {
            // Patch target client session ID (bytes 5..8, Big Endian) into serialized header
            uint32_t sid = client.session_id;
            wireData[5] = static_cast<uint8_t>((sid >> 24) & 0xFF);
            wireData[6] = static_cast<uint8_t>((sid >> 16) & 0xFF);
            wireData[7] = static_cast<uint8_t>((sid >> 8) & 0xFF);
            wireData[8] = static_cast<uint8_t>(sid & 0xFF);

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

    if (hasUsbClients) {
        if (usbServer->BroadcastAudioPacket(wireData) > 0) {
            dispatched = true;
        }
    }

    return dispatched;
}

} // namespace audiostream::network
