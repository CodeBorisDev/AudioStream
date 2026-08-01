#pragma once

#include <cstdint>
#include <string>

namespace audiostream::network::protocol {

constexpr uint16_t STREAM_MAGIC   = 0x4153; // 'A' 'S'
constexpr uint8_t  STREAM_VERSION = 1;

enum class PacketType : uint8_t {
    DiscoverServer = 1,
    ServerInfo     = 2,
    Hello          = 3,
    Heartbeat      = 4,
    Audio          = 5,
    Disconnect     = 6
};

std::string PacketTypeToString(PacketType type);

} // namespace audiostream::network::protocol
