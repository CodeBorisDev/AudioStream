#pragma once

#include <string>
#include <vector>

namespace audiostream::audio::encoder {

struct EncoderCapabilities {
    std::string          opus_version       = "libopus 1.4+";
    std::vector<uint32_t> supported_rates   = {8000, 12000, 16000, 24000, 48000};
    std::vector<uint32_t> supported_channels = {1, 2};
    std::string          application_mode   = "OPUS_APPLICATION_AUDIO";
};

} // namespace audiostream::audio::encoder
