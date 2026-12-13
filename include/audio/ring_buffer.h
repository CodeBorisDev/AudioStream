#pragma once

#include "audio/pcm_frame.h"
#include <vector>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <condition_variable>
#include <chrono>

namespace audiostream::audio {

class RingBuffer {
public:
    // capacity: number of frames the buffer can hold
    // max_frame_size: size of the pre-allocated vector inside each PCMFrame
    RingBuffer(size_t capacity, size_t max_frame_size);
    ~RingBuffer() = default;

    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    // Push raw audio data into the buffer. Thread-safe for the Producer thread.
    bool Push(const uint8_t* raw_data, size_t size, uint64_t timestamp, uint32_t frame_count, uint32_t sample_count);

    // Pop a PCMFrame from the buffer. Thread-safe for the Consumer thread.
    bool Pop(PCMFrame& out_frame);

    // Block briefly until data is available or Wake() is called.
    void WaitForData(std::chrono::milliseconds timeout);
    void Wake();

    // Diagnostics/state helpers
    size_t GetSize() const;
    size_t GetCapacity() const { return capacity_; }
    float GetFillPercentage() const;
    void Clear();

private:
    std::vector<PCMFrame> buffer_;
    size_t capacity_ = 0;
    size_t max_frame_size_ = 0;

    // Align indices to avoid cache line bouncing/false sharing
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};

    std::mutex              wait_mutex_;
    std::condition_variable wait_cv_;
    std::atomic<bool>       woken_{false};
};

} // namespace audiostream::audio
