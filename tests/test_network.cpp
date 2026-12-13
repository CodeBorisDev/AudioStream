#include "network/protocol/packet_serializer.h"
#include "network/protocol/packet_deserializer.h"
#include "network/udp_socket.h"
#include "network/tcp_usb_server.h"
#include "network/client_manager.h"
#include "network/network_statistics.h"
#include "network/streaming_manager.h"
#include "audio/encoder/packet_queue.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cassert>
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>

namespace tests {

void TestProtocolSerializerDeserializer() {
    using namespace audiostream::network::protocol;

    PacketHeader originalHdr;
    originalHdr.magic        = STREAM_MAGIC;
    originalHdr.version      = STREAM_VERSION;
    originalHdr.flags        = 0x01;
    originalHdr.type         = PacketType::Audio;
    originalHdr.session_id   = 0xAABBCCDD;
    originalHdr.sequence     = 12345;
    originalHdr.timestamp    = 9876543210ULL;
    originalHdr.payload_size = 4;

    std::vector<uint8_t> payload = {0x10, 0x20, 0x30, 0x40};

    // Serialize to Big Endian wire format
    std::vector<uint8_t> wireData = PacketSerializer::Serialize(originalHdr, payload);
    assert(wireData.size() == PacketSerializer::HEADER_WIRE_SIZE + 4);

    // Deserialize back
    PacketHeader parsedHdr;
    std::vector<uint8_t> parsedPayload;
    assert(PacketDeserializer::Deserialize(wireData.data(), wireData.size(), parsedHdr, parsedPayload));

    assert(parsedHdr.magic == STREAM_MAGIC);
    assert(parsedHdr.version == STREAM_VERSION);
    assert(parsedHdr.flags == 0x01);
    assert(parsedHdr.type == PacketType::Audio);
    assert(parsedHdr.session_id == 0xAABBCCDD);
    assert(parsedHdr.sequence == 12345);
    assert(parsedHdr.timestamp == 9876543210ULL);
    assert(parsedHdr.payload_size == 4);
    assert(parsedPayload == payload);

    std::cout << "[PASS] Protocol: Big Endian Serialization & Deserialization verified\n";
}

void TestUdpSocketLoopback() {
    using namespace audiostream::network;

    UdpSocket socket1(nullptr);
    UdpSocket socket2(nullptr);

    assert(socket1.Initialize(55551, "127.0.0.1"));
    assert(socket2.Initialize(55552, "127.0.0.1"));

    uint8_t sendData[] = "Hello AudioStream UDP";
    assert(socket1.SendTo("127.0.0.1", 55552, sendData, sizeof(sendData)));

    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    uint8_t recvBuf[128];
    std::string senderIp;
    uint16_t senderPort = 0;

    int bytesRead = socket2.ReceiveFrom(senderIp, senderPort, recvBuf, sizeof(recvBuf));
    assert(bytesRead == sizeof(sendData));
    assert(senderPort == 55551);

    socket1.Close();
    socket2.Close();

    std::cout << "[PASS] UdpSocket: Loopback bind and datagram send/receive verified\n";
}

void TestClientManagerLifecycle() {
    using namespace audiostream::network;

    ClientManager cm(nullptr);
    assert(cm.GetClients().empty());

    cm.AddOrUpdateClient("192.168.1.50", 6000, 101, "Test Phone");
    assert(cm.GetClients().size() == 1);
    assert(cm.GetActiveClientCount() == 1);

    auto clients = cm.GetClients();
    assert(clients[0].ip == "192.168.1.50");
    assert(clients[0].port == 6000);
    assert(clients[0].device_name == "Test Phone");
    assert(clients[0].state == ClientState::Streaming);

    // Timeout check (short threshold 50ms)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    cm.TimeoutInactiveClients(50);
    assert(cm.GetClients().empty());

    std::cout << "[PASS] ClientManager: Add, query, active count, and timeout purge verified\n";
}

void TestStreamingManagerEndToEnd() {
    using namespace audiostream::network;
    using namespace audiostream::audio::encoder;

    StreamingManager manager(nullptr);
    audiostream::core::NetworkConfig config{55553, "127.0.0.1", 8, 5000};
    assert(manager.Initialize(config));

    auto packetQueue = std::make_shared<PacketQueue>(10);
    assert(manager.Start(packetQueue));
    assert(manager.GetState() == NetworkState::Running);

    // Register a client
    auto clientMgr = manager.GetClientManager();
    clientMgr->AddOrUpdateClient("127.0.0.1", 55554, 999, "Receiver App");

    // Create receiver socket to verify audio datagram receipt
    UdpSocket receiverSocket(nullptr);
    assert(receiverSocket.Initialize(55554, "127.0.0.1"));

    // Push EncodedPacket to queue
    EncodedPacket pkt;
    pkt.header.sequence = 77;
    pkt.header.timestamp = 8888;
    pkt.payload = {0xDE, 0xAD, 0xBE, 0xEF};
    assert(packetQueue->Push(pkt));

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    uint8_t buffer[512];
    std::string senderIp;
    uint16_t senderPort = 0;
    int bytesRead = receiverSocket.ReceiveFrom(senderIp, senderPort, buffer, sizeof(buffer));
    assert(bytesRead > 0);

    protocol::PacketHeader hdr;
    std::vector<uint8_t> payload;
    assert(protocol::PacketDeserializer::Deserialize(buffer, static_cast<size_t>(bytesRead), hdr, payload));

    assert(hdr.sequence == 77);
    assert(hdr.session_id == 999);
    assert(hdr.type == protocol::PacketType::Audio);
    assert(payload == pkt.payload);

    receiverSocket.Close();
    manager.Stop();
    assert(manager.GetState() == NetworkState::Idle);

    std::cout << "[PASS] StreamingManager: Multi-threaded UDP streaming end-to-end verified\n";
}

void TestStreamingManagerUsbTcp() {
    using namespace audiostream::network;
    using namespace audiostream::audio::encoder;

    StreamingManager manager(nullptr);
    audiostream::core::NetworkConfig netCfg{55555, "127.0.0.1", 8, 5000};
    audiostream::core::UsbConfig     usbCfg{"usb", true, 55556, false, "auto"};
    assert(manager.Initialize(netCfg, usbCfg, "Test USB Server"));

    auto packetQueue = std::make_shared<PacketQueue>(10);
    assert(manager.Start(packetQueue));
    assert(!manager.IsUdpEnabled());
    assert(manager.IsUsbEnabled());

    // Connect a TCP client simulating phone over `adb reverse tcp:55556 tcp:55556`
    TcpUsbServer dummyWsaInit(nullptr); // Ensures WSAStartup is active
    (void)dummyWsaInit;

    // Raw Winsock2 client connect to 127.0.0.1:55556
    SOCKET cli = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(cli != INVALID_SOCKET);

    sockaddr_in srvAddr{};
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port   = htons(55556);
    inet_pton(AF_INET, "127.0.0.1", &srvAddr.sin_addr);
    assert(connect(cli, reinterpret_cast<sockaddr*>(&srvAddr), sizeof(srvAddr)) == 0);

    // Send Hello over USB TCP
    protocol::PacketHeader helloHdr;
    helloHdr.type       = protocol::PacketType::Hello;
    helloHdr.session_id = 4242;
    std::string devName = "Pixel USB";
    helloHdr.payload_size = static_cast<uint16_t>(devName.size());
    auto helloWire = protocol::PacketSerializer::Serialize(
        helloHdr, reinterpret_cast<const uint8_t*>(devName.data()), devName.size());
    assert(send(cli, reinterpret_cast<const char*>(helloWire.data()), static_cast<int>(helloWire.size()), 0) ==
           static_cast<int>(helloWire.size()));

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // Push EncodedPacket to queue
    EncodedPacket pkt;
    pkt.header.sequence  = 88;
    pkt.header.timestamp = 9999;
    pkt.payload = {0xAA, 0xBB, 0xCC, 0xDD};
    assert(packetQueue->Push(pkt));

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    uint8_t rxBuf[512];
    int totalRead = recv(cli, reinterpret_cast<char*>(rxBuf), sizeof(rxBuf), 0);
    assert(totalRead >= static_cast<int>(protocol::PacketSerializer::HEADER_WIRE_SIZE));

    // Walk framed packets in rxBuf (ServerInfo ACK + Audio packet)
    bool sawServerInfo = false;
    bool sawAudio      = false;
    size_t offset      = 0;
    while (offset + protocol::PacketSerializer::HEADER_WIRE_SIZE <= static_cast<size_t>(totalRead)) {
        protocol::PacketHeader parsedHdr;
        std::vector<uint8_t>   parsedPayload;
        assert(protocol::PacketDeserializer::Deserialize(
            rxBuf + offset, static_cast<size_t>(totalRead) - offset, parsedHdr, parsedPayload));
        if (parsedHdr.type == protocol::PacketType::ServerInfo) {
            sawServerInfo = true;
        } else if (parsedHdr.type == protocol::PacketType::Audio) {
            assert(parsedHdr.session_id == 4242);
            assert(parsedHdr.sequence == 88);
            assert(parsedPayload == pkt.payload);
            sawAudio = true;
        }
        offset += protocol::PacketSerializer::HEADER_WIRE_SIZE + parsedHdr.payload_size;
    }
    assert(sawServerInfo);
    assert(sawAudio);

    closesocket(cli);
    manager.Stop();
    std::cout << "[PASS] StreamingManager: USB Direct TCP (ADB reverse framing) end-to-end verified\n";
}

} // namespace tests

void RunNetworkTests() {
    std::cout << "\n== UDP Networking & Streaming Protocol Tests ==\n";
    tests::TestProtocolSerializerDeserializer();
    tests::TestUdpSocketLoopback();
    tests::TestClientManagerLifecycle();
    tests::TestStreamingManagerEndToEnd();
    tests::TestStreamingManagerUsbTcp();
    std::cout << "== All Network Tests Passed ==\n\n";
}
