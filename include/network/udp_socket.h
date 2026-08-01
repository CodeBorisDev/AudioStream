#pragma once

#include "logger/logger.h"
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

namespace audiostream::network {

class UdpSocket {
public:
    explicit UdpSocket(std::shared_ptr<logger::Logger> logger);
    ~UdpSocket();

    // Initialize socket and bind to local port / bindAddress
    bool Initialize(uint16_t port, const std::string& bindAddress = "0.0.0.0");

    // Send data to specific IP and port
    bool SendTo(const std::string& destIp, uint16_t destPort, const uint8_t* data, size_t size);

    // Receive data (non-blocking or blocking)
    int ReceiveFrom(std::string& outSenderIp, uint16_t& outSenderPort, uint8_t* buffer, size_t maxLen);

    // Socket options
    bool SetNonBlocking(bool nonBlocking);
    bool SetSendBufferSize(int sizeBytes);
    bool SetReceiveBufferSize(int sizeBytes);

    // Close and release socket
    void Close();

    // Helpers
    bool IsOpen() const { return isOpen_; }
    uint16_t GetBoundPort() const { return bound_port_; }
    
    // Discover active local LAN/Wi-Fi IPv4 addresses
    static std::vector<std::string> GetLocalIPAddresses();

private:
    std::shared_ptr<logger::Logger> logger_;
    uint64_t                        socket_handle_{~0ULL};
    uint16_t                        bound_port_{0};
    bool                            isOpen_{false};
    bool                            wsa_initialized_{false};
};

} // namespace audiostream::network
