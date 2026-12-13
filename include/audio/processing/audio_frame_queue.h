#pragma once

#include "audio/pcm_frame.h"
#include <vector>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <condition_variable>
#include <chrono>

namespace audiostream::audio::processing {

class AudioFrameQueue {
public:
    explicit AudioFrameQueue(size_t capacity = 250);
    ~AudioFrameQueue() = default;

    // Push a validated frame into the queue (Lock-free SPSC)
    bool Push(const PCMFrame& frame);

    // Pop a validated frame from the queue (Lock-free SPSC)
    bool Pop(PCMFrame& outFrame);

    // Block briefly until data is available or Wake() is called
    void WaitForData(std::chrono::milliseconds timeout);
    void Wake();

    // Clear the queue
    void Clear();

    // Capacity & Size metrics
    size_t GetCapacity() const;
    size_t GetSize() const;
    size_t GetAvailableSlots() const;
    bool   IsEmpty() const;
    bool   IsFull() const;

private:
    std::vector<PCMFrame> buffer_;
    size_t capacity_{250};
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};

    std::mutex              wait_mutex_;
    std::condition_variable wait_cv_;
    std::atomic<bool>       woken_{false};
};

} // namespace audiostream::audio::processing
