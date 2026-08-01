#pragma once

#include "network/protocol/packet_header.h"
#include <vector>
#include <cstdint>
#include <cstddef>

namespace audiostream::network::protocol {

class PacketSerializer {
public:
    PacketSerializer() = default;
    ~PacketSerializer() = default;

    // Header length in bytes on the wire:
    // 2 (magic) + 1 (version) + 1 (flags) + 1 (type) + 4 (session_id) + 4 (sequence) + 8 (timestamp) + 2 (payload_size) = 23 bytes
    static constexpr size_t HEADER_WIRE_SIZE = 23;

    // Serialize header and payload into wire vector (Big Endian)
    static std::vector<uint8_t> Serialize(const PacketHeader& header, const uint8_t* payloadData, size_t payloadSize);

    // Serialize header and payload vector into wire vector
    static std::vector<uint8_t> Serialize(const PacketHeader& header, const std::vector<uint8_t>& payload);
};

} // namespace audiostream::network::protocol
