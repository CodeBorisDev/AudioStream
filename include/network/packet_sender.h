#pragma once

#include "audio/encoder/packet_queue.h"
#include "network/udp_socket.h"
#include "network/client_manager.h"
#include "network/network_statistics.h"
#include "network/tcp_usb_server.h"
#include "logger/logger.h"
#include <memory>
#include <chrono>

namespace audiostream::network {

class PacketSender {
public:
    PacketSender(std::shared_ptr<logger::Logger>        logger,
                 std::shared_ptr<UdpSocket>             socket,
                 std::shared_ptr<ClientManager>         clientManager,
                 std::shared_ptr<NetworkStatistics>     stats);
    ~PacketSender() = default;

    // Process and send next available encoded packet from queue to all active UDP & USB TCP clients
    bool SendNextPacket(std::shared_ptr<audio::encoder::PacketQueue> packetQueue,
                        TcpUsbServer* usbServer = nullptr);

private:
    std::shared_ptr<logger::Logger>    logger_;
    std::shared_ptr<UdpSocket>         socket_;
    std::shared_ptr<ClientManager>     client_manager_;
    std::shared_ptr<NetworkStatistics> stats_;
    std::chrono::steady_clock::time_point last_send_time_;
};

} // namespace audiostream::network
