#include "audio/processing/pipeline_statistics.h"

namespace audiostream::audio::processing {

void PipelineStatistics::Reset() {
    frames_processed_.store(0, std::memory_order_relaxed);
    frames_rejected_.store(0, std::memory_order_relaxed);
    processing_time_us_.store(0.0, std::memory_order_relaxed);
    pipeline_latency_ms_.store(0.0f, std::memory_order_relaxed);
    queue_size_.store(0, std::memory_order_relaxed);
    queue_capacity_.store(0, std::memory_order_relaxed);
}

void PipelineStatistics::IncrementFramesProcessed(uint64_t count) {
    frames_processed_.fetch_add(count, std::memory_order_relaxed);
}

void PipelineStatistics::IncrementFramesRejected(uint64_t count) {
    frames_rejected_.fetch_add(count, std::memory_order_relaxed);
}

void PipelineStatistics::SetProcessingTimeUs(double microseconds) {
    processing_time_us_.store(microseconds, std::memory_order_relaxed);
}

void PipelineStatistics::SetPipelineLatencyMs(float milliseconds) {
    pipeline_latency_ms_.store(milliseconds, std::memory_order_relaxed);
}

void PipelineStatistics::SetQueueMetrics(size_t currentSize, size_t capacity) {
    queue_size_.store(currentSize, std::memory_order_relaxed);
    queue_capacity_.store(capacity, std::memory_order_relaxed);
}

void PipelineStatistics::UpdateRates(double elapsedSecs) {
    if (elapsedSecs <= 0.0) return;
    uint64_t currentFrames = frames_processed_.load(std::memory_order_relaxed);
    double fps = static_cast<double>(currentFrames - last_frames_) / elapsedSecs;
    fps_.store(fps, std::memory_order_relaxed);
    last_frames_ = currentFrames;
}

double PipelineStatistics::GetFps() const {
    return fps_.load(std::memory_order_relaxed);
}

uint64_t PipelineStatistics::GetFramesProcessed() const {
    return frames_processed_.load(std::memory_order_relaxed);
}

uint64_t PipelineStatistics::GetFramesRejected() const {
    return frames_rejected_.load(std::memory_order_relaxed);
}

double PipelineStatistics::GetProcessingTimeUs() const {
    return processing_time_us_.load(std::memory_order_relaxed);
}

float PipelineStatistics::GetPipelineLatencyMs() const {
    return pipeline_latency_ms_.load(std::memory_order_relaxed);
}

size_t PipelineStatistics::GetQueueSize() const {
    return queue_size_.load(std::memory_order_relaxed);
}

size_t PipelineStatistics::GetQueueCapacity() const {
    return queue_capacity_.load(std::memory_order_relaxed);
}

size_t PipelineStatistics::GetAvailableQueueSlots() const {
    size_t cap  = queue_capacity_.load(std::memory_order_relaxed);
    size_t sz   = queue_size_.load(std::memory_order_relaxed);
    return (sz <= cap) ? (cap - sz) : 0;
}

float PipelineStatistics::GetQueueFillPercentage() const {
    size_t cap = queue_capacity_.load(std::memory_order_relaxed);
    if (cap == 0) return 0.0f;
    size_t sz = queue_size_.load(std::memory_order_relaxed);
    return (static_cast<float>(sz) / static_cast<float>(cap)) * 100.0f;
}

} // namespace audiostream::audio::processing
