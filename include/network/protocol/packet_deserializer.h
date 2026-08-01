#pragma once

#include "network/protocol/packet_header.h"
#include <vector>
#include <cstdint>
#include <cstddef>

namespace audiostream::network::protocol {

class PacketDeserializer {
public:
    PacketDeserializer() = default;
    ~PacketDeserializer() = default;

    // Deserialize raw wire bytes into PacketHeader and payload vector
    static bool Deserialize(const uint8_t* wireData, size_t wireSize, PacketHeader& outHeader, std::vector<uint8_t>& outPayload);
};

} // namespace audiostream::network::protocol
