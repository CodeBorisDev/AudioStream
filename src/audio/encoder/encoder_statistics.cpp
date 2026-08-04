#include "audio/encoder/encoder_statistics.h"

namespace audiostream::audio::encoder {

void EncoderStatistics::Reset() {
    frames_encoded_.store(0, std::memory_order_relaxed);
    frames_failed_.store(0, std::memory_order_relaxed);
    packets_generated_.store(0, std::memory_order_relaxed);
    encode_time_us_.store(0.0, std::memory_order_relaxed);
    queue_size_.store(0, std::memory_order_relaxed);
    queue_capacity_.store(0, std::memory_order_relaxed);
}

void EncoderStatistics::IncrementFramesEncoded(uint64_t count) {
    frames_encoded_.fetch_add(count, std::memory_order_relaxed);
}

void EncoderStatistics::IncrementFramesFailed(uint64_t count) {
    frames_failed_.fetch_add(count, std::memory_order_relaxed);
}

void EncoderStatistics::IncrementPacketsGenerated(uint64_t count) {
    packets_generated_.fetch_add(count, std::memory_order_relaxed);
}

void EncoderStatistics::SetEncodeTimeUs(double microseconds) {
    encode_time_us_.store(microseconds, std::memory_order_relaxed);
}

void EncoderStatistics::SetCurrentBitrate(int bitrate) {
    current_bitrate_.store(bitrate, std::memory_order_relaxed);
}

void EncoderStatistics::SetQueueMetrics(size_t currentSize, size_t capacity) {
    queue_size_.store(currentSize, std::memory_order_relaxed);
    queue_capacity_.store(capacity, std::memory_order_relaxed);
}

void EncoderStatistics::UpdateRates(double elapsedSecs) {
    if (elapsedSecs <= 0.0) return;
    uint64_t currentFrames = frames_encoded_.load(std::memory_order_relaxed);
    double fps = static_cast<double>(currentFrames - last_frames_) / elapsedSecs;
    fps_.store(fps, std::memory_order_relaxed);
    last_frames_ = currentFrames;
}

double EncoderStatistics::GetFps() const {
    return fps_.load(std::memory_order_relaxed);
}

uint64_t EncoderStatistics::GetFramesEncoded() const {
    return frames_encoded_.load(std::memory_order_relaxed);
}

uint64_t EncoderStatistics::GetFramesFailed() const {
    return frames_failed_.load(std::memory_order_relaxed);
}

uint64_t EncoderStatistics::GetPacketsGenerated() const {
    return packets_generated_.load(std::memory_order_relaxed);
}

double EncoderStatistics::GetEncodeTimeUs() const {
    return encode_time_us_.load(std::memory_order_relaxed);
}

int EncoderStatistics::GetCurrentBitrate() const {
    return current_bitrate_.load(std::memory_order_relaxed);
}

size_t EncoderStatistics::GetQueueSize() const {
    return queue_size_.load(std::memory_order_relaxed);
}

size_t EncoderStatistics::GetQueueCapacity() const {
    return queue_capacity_.load(std::memory_order_relaxed);
}

size_t EncoderStatistics::GetAvailableQueueSlots() const {
    size_t cap  = queue_capacity_.load(std::memory_order_relaxed);
    size_t sz   = queue_size_.load(std::memory_order_relaxed);
    return (sz <= cap) ? (cap - sz) : 0;
}

float EncoderStatistics::GetQueueFillPercentage() const {
    size_t cap = queue_capacity_.load(std::memory_order_relaxed);
    if (cap == 0) return 0.0f;
    size_t sz = queue_size_.load(std::memory_order_relaxed);
    return (static_cast<float>(sz) / static_cast<float>(cap)) * 100.0f;
}

} // namespace audiostream::audio::encoder
