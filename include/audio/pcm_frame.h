#pragma once

#include "audio/audio_format.h"
#include <vector>
#include <cstdint>

namespace audiostream::audio {

struct FrameMetadata {
    uint64_t    timestamp = 0;
    uint32_t    sequence  = 0;
    bool        silent    = false;
    AudioFormat format;
};

struct PCMFrame {
    FrameMetadata         metadata;
    uint64_t              timestamp    = 0; // Keeps backward compatibility with legacy calls
    uint32_t              frame_count  = 0; // Number of audio frames (e.g., 960)
    uint32_t              sample_count = 0; // frame_count * channels
    uint32_t              data_size    = 0; // Size of raw audio data in bytes
    std::vector<uint8_t>  data;
};

} // namespace audiostream::audio
