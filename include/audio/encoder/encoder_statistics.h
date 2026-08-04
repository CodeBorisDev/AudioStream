#pragma once

#include <atomic>
#include <cstdint>
#include <cstddef>

namespace audiostream::audio::encoder {

class EncoderStatistics {
public:
    EncoderStatistics() = default;
    ~EncoderStatistics() = default;

    // Reset statistics counters
    void Reset();

    // Incrementers & Setters
    void IncrementFramesEncoded(uint64_t count = 1);
    void IncrementFramesFailed(uint64_t count = 1);
    void IncrementPacketsGenerated(uint64_t count = 1);
    void SetEncodeTimeUs(double microseconds);
    void SetCurrentBitrate(int bitrate);
    void SetQueueMetrics(size_t currentSize, size_t capacity);
    void UpdateRates(double elapsedSecs);

    // Getters
    double   GetFps() const;
    uint64_t GetFramesEncoded() const;
    uint64_t GetFramesFailed() const;
    uint64_t GetPacketsGenerated() const;
    double   GetEncodeTimeUs() const;
    int      GetCurrentBitrate() const;
    size_t   GetQueueSize() const;
    size_t   GetQueueCapacity() const;
    size_t   GetAvailableQueueSlots() const;
    float    GetQueueFillPercentage() const;

private:
    std::atomic<uint64_t> frames_encoded_{0};
    std::atomic<uint64_t> frames_failed_{0};
    std::atomic<uint64_t> packets_generated_{0};
    std::atomic<double>   encode_time_us_{0.0};
    std::atomic<int>      current_bitrate_{192000};
    std::atomic<size_t>   queue_size_{0};
    std::atomic<size_t>   queue_capacity_{0};
    std::atomic<double>   fps_{0.0};
    uint64_t              last_frames_{0};
};

} // namespace audiostream::audio::encoder
