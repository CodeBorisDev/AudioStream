#pragma once

#include <atomic>
#include <cstdint>
#include <cstddef>

namespace audiostream::audio::processing {

class PipelineStatistics {
public:
    PipelineStatistics() = default;
    ~PipelineStatistics() = default;

    // Reset statistics counters
    void Reset();

    // Incrementers and Setters
    void IncrementFramesProcessed(uint64_t count = 1);
    void IncrementFramesRejected(uint64_t count = 1);
    void SetProcessingTimeUs(double microseconds);
    void SetPipelineLatencyMs(float milliseconds);
    void SetQueueMetrics(size_t currentSize, size_t capacity);
    void UpdateRates(double elapsedSecs);

    // Getters
    double   GetFps() const;
    uint64_t GetFramesProcessed() const;
    uint64_t GetFramesRejected() const;
    double   GetProcessingTimeUs() const;
    float    GetPipelineLatencyMs() const;
    size_t   GetQueueSize() const;
    size_t   GetQueueCapacity() const;
    size_t   GetAvailableQueueSlots() const;
    float    GetQueueFillPercentage() const;

private:
    std::atomic<uint64_t> frames_processed_{0};
    std::atomic<uint64_t> frames_rejected_{0};
    std::atomic<double>   processing_time_us_{0.0};
    std::atomic<float>    pipeline_latency_ms_{0.0f};
    std::atomic<size_t>   queue_size_{0};
    std::atomic<size_t>   queue_capacity_{0};
    std::atomic<double>   fps_{0.0};
    uint64_t              last_frames_{0};
};

} // namespace audiostream::audio::processing
