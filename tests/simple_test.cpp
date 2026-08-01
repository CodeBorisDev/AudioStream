#include "network/protocol/packet_serializer.h"
#include "network/protocol/packet_deserializer.h"
#include "network/udp_socket.h"
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <atomic>

using namespace audiostream::network;
using namespace audiostream::network::protocol;

int main() {
    std::cout << "=====================================================\n";
    std::cout << "   AudioStream Continuous Receiver Test Client\n";
    std::cout << "=====================================================\n\n";

    std::cout << "[Client] Initializing client UDP socket...\n";
    UdpSocket clientSocket(nullptr);
    if (!clientSocket.Initialize(0, "0.0.0.0")) { // Bind to dynamic ephemeral port
        std::cerr << "[Client] ERROR: Could not create UDP socket.\n";
        return 1;
    }

    std::cout << "[Client] Bound to local port: " << clientSocket.GetBoundPort() << "\n";
    std::cout << "[Client] Target server: 127.0.0.1:5000\n\n";
    std::cout << "[Client] Waiting for client to connect...\n";
    
    // 1. Send DISCOVER_SERVER packet
    std::cout << "[Client] Sending DISCOVER_SERVER packet...\n";
    PacketHeader discHdr;
    discHdr.magic        = STREAM_MAGIC;
    discHdr.version      = STREAM_VERSION;
    discHdr.type         = PacketType::DiscoverServer;
    discHdr.timestamp    = 1000;
    discHdr.payload_size = 0;

    auto discWire = PacketSerializer::Serialize(discHdr, nullptr, 0);
    clientSocket.SendTo("127.0.0.1", 5000, discWire.data(), discWire.size());

    // Wait for SERVER_INFO
    uint8_t buffer[4096];
    std::string senderIp;
    uint16_t senderPort = 0;
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    int bytesRead = clientSocket.ReceiveFrom(senderIp, senderPort, buffer, sizeof(buffer));
    if (bytesRead > 0) {
        PacketHeader respHdr;
        std::vector<uint8_t> payload;
        if (PacketDeserializer::Deserialize(buffer, bytesRead, respHdr, payload)) {
            std::string serverName(payload.begin(), payload.end());
            std::cout << "[Client] Discovered Server: \"" << serverName << "\" at " << senderIp << ":" << senderPort << "\n";
        }
    } else {
        std::cout << "[Client] Notice: No discovery response (is AudioStreamServer.exe running?). Proceeding with HELLO...\n";
    }

    // 2. Send HELLO packet to register
    std::cout << "[Client] Sending HELLO packet (Device: 'Windows Test Receiver')...\n";
    PacketHeader helloHdr;
    helloHdr.magic        = STREAM_MAGIC;
    helloHdr.version      = STREAM_VERSION;
    helloHdr.type         = PacketType::Hello;
    helloHdr.session_id   = 8888;
    helloHdr.sequence     = 1;
    helloHdr.timestamp    = 2000;

    std::string devName = "Windows Test Receiver";
    helloHdr.payload_size = static_cast<uint16_t>(devName.size());

    auto helloWire = PacketSerializer::Serialize(helloHdr, reinterpret_cast<const uint8_t*>(devName.data()), devName.size());
    clientSocket.SendTo("127.0.0.1", 5000, helloWire.data(), helloWire.size());

    std::atomic<bool> running{true};

    // 3. Heartbeat thread sending periodic HEARTBEAT datagrams every 1 second
    std::thread heartbeatThread([&]() {
        uint32_t hbSeq = 1;
        while (running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            if (!running.load()) break;

            PacketHeader hbHdr;
            hbHdr.magic        = STREAM_MAGIC;
            hbHdr.version      = STREAM_VERSION;
            hbHdr.type         = PacketType::Heartbeat;
            hbHdr.session_id   = 8888;
            hbHdr.sequence     = hbSeq++;
            hbHdr.timestamp    = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
            hbHdr.payload_size = 0;

            auto hbWire = PacketSerializer::Serialize(hbHdr, nullptr, 0);
            clientSocket.SendTo("127.0.0.1", 5000, hbWire.data(), hbWire.size());
        }
    });

    std::cout << "\n=====================================================\n";
    std::cout << "   LISTENING FOR LIVE AUDIO STREAM PACKETS...\n";
    std::cout << "   (Press Ctrl+C to stop)\n";
    std::cout << "=====================================================\n\n";

    uint64_t packetCount = 0;
    uint64_t totalBytes  = 0;
    auto startTime = std::chrono::steady_clock::now();

    while (running.load()) {
        bytesRead = clientSocket.ReceiveFrom(senderIp, senderPort, buffer, sizeof(buffer));
        if (bytesRead > 0) {
            PacketHeader audioHdr;
            std::vector<uint8_t> payload;
            if (PacketDeserializer::Deserialize(buffer, bytesRead, audioHdr, payload)) {
                if (audioHdr.type == PacketType::Audio) {
                    packetCount++;
                    totalBytes += bytesRead;

                    auto now = std::chrono::steady_clock::now();
                    double elapsed = std::chrono::duration<double>(now - startTime).count();
                    double kbps = elapsed > 0 ? (totalBytes * 8.0 / 1000.0) / elapsed : 0.0;

                    std::cout << "\r[Receiver] Pkt #" << packetCount 
                              << " | Seq: " << audioHdr.sequence 
                              << " | Payload: " << payload.size() << " bytes"
                              << " | Speed: " << static_cast<int>(kbps) << " kbps" << std::flush;
                }
            }
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    running.store(false);
    if (heartbeatThread.joinable()) heartbeatThread.join();
    clientSocket.Close();
    return 0;
}
