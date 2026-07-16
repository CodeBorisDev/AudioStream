#pragma once

#include <vector>
#include <cstdint>

namespace audiostream::audio {

struct PCMFrame {
    uint64_t              timestamp    = 0;
    uint32_t              frame_count  = 0;  // number of audio frames (e.g. 960)
    uint32_t              sample_count = 0;  // frame_count * channels
    uint32_t              data_size    = 0;  // size of raw audio data in bytes
    std::vector<uint8_t>  data;
};

} // namespace audiostream::audio
