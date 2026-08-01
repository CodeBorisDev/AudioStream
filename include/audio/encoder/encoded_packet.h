#pragma once

#include <cstdint>
#include <vector>

namespace audiostream::audio::encoder {

struct EncodedPacketHeader {
    uint32_t protocolVersion = 1;
    uint32_t sequence        = 0;
    uint64_t timestamp       = 0;
    bool     silent          = false;
};

struct EncodedPacket {
    EncodedPacketHeader  header;
    std::vector<uint8_t> payload;
};

} // namespace audiostream::audio::encoder
