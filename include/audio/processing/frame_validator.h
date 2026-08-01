#pragma once

#include "audio/pcm_frame.h"
#include "audio/audio_format.h"
#include <string>

namespace audiostream::audio::processing {

enum class ValidationResult {
    Valid,
    EmptyFrame,
    InvalidTimestamp,
    InvalidSampleCount,
    InvalidChannelCount,
    InvalidSampleRate,
    CorruptedFrameSize
};

class FrameValidator {
public:
    FrameValidator() = default;
    ~FrameValidator() = default;

    // Validate a PCM frame against the active audio format contract
    ValidationResult Validate(const PCMFrame& frame, const AudioFormat& format) const;

    // Convert ValidationResult enum to human-readable string
    static std::string ResultToString(ValidationResult result);
};

} // namespace audiostream::audio::processing
