#include "audio/processing/frame_validator.h"

namespace audiostream::audio::processing {

ValidationResult FrameValidator::Validate(const PCMFrame& frame, const AudioFormat& format) const {
    if (frame.data_size == 0 || frame.data.empty()) {
        return ValidationResult::EmptyFrame;
    }

    if (frame.timestamp == 0 && frame.metadata.timestamp == 0) {
        return ValidationResult::InvalidTimestamp;
    }

    if (frame.sample_count == 0 || frame.frame_count == 0) {
        return ValidationResult::InvalidSampleCount;
    }

    if (format.channels == 0 || format.channels > 8) {
        return ValidationResult::InvalidChannelCount;
    }

    if (format.sample_rate < 8000 || format.sample_rate > 192000) {
        return ValidationResult::InvalidSampleRate;
    }

    // Verify raw byte size matches frame count and block alignment
    if (format.block_align > 0) {
        size_t expectedBytes = static_cast<size_t>(frame.frame_count) * format.block_align;
        if (frame.data_size != expectedBytes) {
            return ValidationResult::CorruptedFrameSize;
        }
    }

    return ValidationResult::Valid;
}

std::string FrameValidator::ResultToString(ValidationResult result) {
    switch (result) {
        case ValidationResult::Valid:               return "Valid";
        case ValidationResult::EmptyFrame:          return "Empty frame (0 bytes)";
        case ValidationResult::InvalidTimestamp:     return "Invalid timestamp (0)";
        case ValidationResult::InvalidSampleCount:   return "Invalid sample/frame count (0)";
        case ValidationResult::InvalidChannelCount:  return "Invalid channel count";
        case ValidationResult::InvalidSampleRate:    return "Invalid sample rate";
        case ValidationResult::CorruptedFrameSize:   return "Corrupted frame size mismatch";
        default:                                     return "Unknown validation error";
    }
}

} // namespace audiostream::audio::processing
