#pragma once

#include <cstdint>
#include <string>

namespace audiostream::audio {

enum class SampleFormat {
    Unknown,
    PcmInt16,
    PcmFloat32
};

struct AudioFormat {
    uint32_t     sample_rate       = 48000;
    uint16_t     channels          = 2;
    uint16_t     bits_per_sample   = 32;
    uint16_t     block_align       = 8; // channels * (bits_per_sample / 8)
    uint32_t     channel_mask      = 3; // KSAUDIO_SPEAKER_STEREO (or similar)
    SampleFormat sample_format     = SampleFormat::PcmFloat32;

    std::wstring GetFormatString() const {
        std::wstring fmt = L"";
        if (sample_format == SampleFormat::PcmFloat32) fmt = L"32-bit Float";
        else if (sample_format == SampleFormat::PcmInt16) fmt = L"16-bit PCM";
        else fmt = L"Unknown";
        return std::to_wstring(sample_rate) + L" Hz, " + std::to_wstring(channels) + L" ch, " + fmt;
    }
};

} // namespace audiostream::audio
