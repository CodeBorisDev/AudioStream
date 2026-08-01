#include "network/protocol/packet_types.h"

namespace audiostream::network::protocol {

std::string PacketTypeToString(PacketType type) {
    switch (type) {
        case PacketType::DiscoverServer: return "DISCOVER_SERVER";
        case PacketType::ServerInfo:     return "SERVER_INFO";
        case PacketType::Hello:          return "HELLO";
        case PacketType::Heartbeat:      return "HEARTBEAT";
        case PacketType::Audio:          return "AUDIO";
        case PacketType::Disconnect:     return "DISCONNECT";
        default:                         return "UNKNOWN";
    }
}

} // namespace audiostream::network::protocol
