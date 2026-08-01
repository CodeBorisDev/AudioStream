#pragma once

#include "network/protocol/packet_types.h"
#include <cstdint>

namespace audiostream::network::protocol {

struct PacketHeader {
    uint16_t   magic        = STREAM_MAGIC;
    uint8_t    version      = STREAM_VERSION;
    uint8_t    flags        = 0;
    PacketType type         = PacketType::Audio;
    uint32_t   session_id   = 0;
    uint32_t   sequence     = 0;
    uint64_t   timestamp    = 0;
    uint16_t   payload_size = 0;
};

} // namespace audiostream::network::protocol
