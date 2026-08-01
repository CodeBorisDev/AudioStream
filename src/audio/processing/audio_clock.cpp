#include "audio/processing/audio_clock.h"

namespace audiostream::audio::processing {

AudioClock::AudioClock() {
    Reset();
}

void AudioClock::Reset() {
    start_time_ = std::chrono::steady_clock::now();
    total_captured_frames_     = 0;
    sequence_counter_          = 0;
    accumulated_audio_seconds_ = 0.0;
    drift_ms_                  = 0.0;
    initialized_               = true;
}

void AudioClock::Update(uint64_t /*frameTimestamp*/, uint32_t frameCount, uint32_t sampleRate) {
    if (!initialized_) Reset();

    total_captured_frames_ += frameCount;
    if (sampleRate > 0) {
        accumulated_audio_seconds_ = static_cast<double>(total_captured_frames_) / static_cast<double>(sampleRate);
    }

    double systemSec = GetElapsedSystemTimeSeconds();
    drift_ms_ = (accumulated_audio_seconds_ - systemSec) * 1000.0;
}

double AudioClock::GetElapsedSystemTimeSeconds() const {
    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> diff = now - start_time_;
    return diff.count();
}

double AudioClock::GetAccumulatedAudioTimeSeconds() const {
    return accumulated_audio_seconds_;
}

double AudioClock::GetClockDriftMs() const {
    return drift_ms_;
}

uint32_t AudioClock::GetNextSequenceNumber() {
    return sequence_counter_++;
}

} // namespace audiostream::audio::processing
