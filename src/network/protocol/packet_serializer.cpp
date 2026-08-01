#include "network/protocol/packet_serializer.h"
#include <cstring>

namespace audiostream::network::protocol {

std::vector<uint8_t> PacketSerializer::Serialize(const PacketHeader& header, const uint8_t* payloadData, size_t payloadSize) {
    uint16_t actualPayloadSize = static_cast<uint16_t>(payloadSize);
    std::vector<uint8_t> wireBuffer(HEADER_WIRE_SIZE + actualPayloadSize);

    size_t offset = 0;

    // 1. Magic (uint16)
    wireBuffer[offset++] = static_cast<uint8_t>((header.magic >> 8) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>(header.magic & 0xFF);

    // 2. Version (uint8)
    wireBuffer[offset++] = header.version;

    // 3. Flags (uint8)
    wireBuffer[offset++] = header.flags;

    // 4. Type (uint8)
    wireBuffer[offset++] = static_cast<uint8_t>(header.type);

    // 5. Session ID (uint32)
    wireBuffer[offset++] = static_cast<uint8_t>((header.session_id >> 24) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((header.session_id >> 16) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((header.session_id >> 8) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>(header.session_id & 0xFF);

    // 6. Sequence (uint32)
    wireBuffer[offset++] = static_cast<uint8_t>((header.sequence >> 24) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((header.sequence >> 16) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((header.sequence >> 8) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>(header.sequence & 0xFF);

    // 7. Timestamp (uint64)
    uint64_t ts = header.timestamp;
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 56) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 48) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 40) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 32) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 24) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 16) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>((ts >> 8) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>(ts & 0xFF);

    // 8. Payload Size (uint16)
    wireBuffer[offset++] = static_cast<uint8_t>((actualPayloadSize >> 8) & 0xFF);
    wireBuffer[offset++] = static_cast<uint8_t>(actualPayloadSize & 0xFF);

    // 9. Payload bytes
    if (payloadData && actualPayloadSize > 0) {
        std::memcpy(wireBuffer.data() + offset, payloadData, actualPayloadSize);
    }

    return wireBuffer;
}

std::vector<uint8_t> PacketSerializer::Serialize(const PacketHeader& header, const std::vector<uint8_t>& payload) {
    return Serialize(header, payload.data(), payload.size());
}

} // namespace audiostream::network::protocol
