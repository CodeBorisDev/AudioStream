#include "network/protocol/packet_deserializer.h"
#include "network/protocol/packet_serializer.h"
#include <cstring>

namespace audiostream::network::protocol {

bool PacketDeserializer::Deserialize(const uint8_t* wireData, size_t wireSize, PacketHeader& outHeader, std::vector<uint8_t>& outPayload) {
    if (!wireData || wireSize < PacketSerializer::HEADER_WIRE_SIZE) {
        return false;
    }

    size_t offset = 0;

    // 1. Magic (uint16)
    outHeader.magic = (static_cast<uint16_t>(wireData[offset]) << 8) | static_cast<uint16_t>(wireData[offset + 1]);
    offset += 2;

    if (outHeader.magic != STREAM_MAGIC) {
        return false; // Bad magic header
    }

    // 2. Version (uint8)
    outHeader.version = wireData[offset++];

    // 3. Flags (uint8)
    outHeader.flags = wireData[offset++];

    // 4. Type (uint8)
    outHeader.type = static_cast<PacketType>(wireData[offset++]);

    // 5. Session ID (uint32)
    outHeader.session_id = (static_cast<uint32_t>(wireData[offset]) << 24) |
                           (static_cast<uint32_t>(wireData[offset + 1]) << 16) |
                           (static_cast<uint32_t>(wireData[offset + 2]) << 8) |
                           static_cast<uint32_t>(wireData[offset + 3]);
    offset += 4;

    // 6. Sequence (uint32)
    outHeader.sequence = (static_cast<uint32_t>(wireData[offset]) << 24) |
                          (static_cast<uint32_t>(wireData[offset + 1]) << 16) |
                          (static_cast<uint32_t>(wireData[offset + 2]) << 8) |
                          static_cast<uint32_t>(wireData[offset + 3]);
    offset += 4;

    // 7. Timestamp (uint64)
    outHeader.timestamp = (static_cast<uint64_t>(wireData[offset]) << 56) |
                           (static_cast<uint64_t>(wireData[offset + 1]) << 48) |
                           (static_cast<uint64_t>(wireData[offset + 2]) << 40) |
                           (static_cast<uint64_t>(wireData[offset + 3]) << 32) |
                           (static_cast<uint64_t>(wireData[offset + 4]) << 24) |
                           (static_cast<uint64_t>(wireData[offset + 5]) << 16) |
                           (static_cast<uint64_t>(wireData[offset + 6]) << 8) |
                           static_cast<uint64_t>(wireData[offset + 7]);
    offset += 8;

    // 8. Payload Size (uint16)
    outHeader.payload_size = (static_cast<uint16_t>(wireData[offset]) << 8) | static_cast<uint16_t>(wireData[offset + 1]);
    offset += 2;

    if (wireSize < offset + outHeader.payload_size) {
        return false; // Truncated payload
    }

    // 9. Payload bytes
    outPayload.resize(outHeader.payload_size);
    if (outHeader.payload_size > 0) {
        std::memcpy(outPayload.data(), wireData + offset, outHeader.payload_size);
    }

    return true;
}

} // namespace audiostream::network::protocol
