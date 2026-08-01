#pragma once

#include <chrono>
#include <cstdint>

namespace audiostream::audio::processing {

class AudioClock {
public:
    AudioClock();
    ~AudioClock() = default;

    // Reset clock and record starting steady_clock time point
    void Reset();

    // Register a frame's processing event and compute drift
    void Update(uint64_t frameTimestamp, uint32_t frameCount, uint32_t sampleRate);

    // Get elapsed physical time in seconds according to steady_clock
    double GetElapsedSystemTimeSeconds() const;

    // Get total accumulated audio time in seconds calculated from sample counts
    double GetAccumulatedAudioTimeSeconds() const;

    // Get clock drift in milliseconds (Audio time vs System time)
    double GetClockDriftMs() const;

    // Get sequence index
    uint32_t GetNextSequenceNumber();

private:
    std::chrono::steady_clock::time_point start_time_;
    uint64_t total_captured_frames_{0};
    uint32_t sequence_counter_{0};
    double   accumulated_audio_seconds_{0.0};
    double   drift_ms_{0.0};
    bool     initialized_{false};
};

} // namespace audiostream::audio::processing
