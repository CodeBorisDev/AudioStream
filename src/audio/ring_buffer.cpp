#include "audio/ring_buffer.h"
#include <algorithm>
#include <cstring>

namespace audiostream::audio {

RingBuffer::RingBuffer(size_t capacity, size_t max_frame_size)
    : capacity_(capacity), max_frame_size_(max_frame_size) {
    buffer_.resize(capacity_);
    for (auto& frame : buffer_) {
        frame.data.resize(max_frame_size_);
    }
}

bool RingBuffer::Push(const uint8_t* raw_data, size_t size, uint64_t timestamp, uint32_t frame_count, uint32_t sample_count) {
    if (!raw_data || size == 0) return false;

    size_t h = head_.load(std::memory_order_acquire);
    size_t t = tail_.load(std::memory_order_relaxed);

    // Buffer is full if size reaches capacity
    if ((t - h) >= capacity_) {
        return false;
    }

    // Clip to preallocated boundary to avoid heap reallocation
    size_t copy_size = std::min(size, max_frame_size_);
    auto& slot = buffer_[t % capacity_];
    
    slot.timestamp = timestamp;
    slot.frame_count = frame_count;
    slot.sample_count = sample_count;
    slot.data_size = static_cast<uint32_t>(copy_size);

    std::memcpy(slot.data.data(), raw_data, copy_size);

    tail_.store(t + 1, std::memory_order_release);
    wait_cv_.notify_one();
    return true;
}

bool RingBuffer::Pop(PCMFrame& out_frame) {
    size_t t = tail_.load(std::memory_order_acquire);
    size_t h = head_.load(std::memory_order_relaxed);

    if (h == t) {
        return false; // Empty
    }

    const auto& slot = buffer_[h % capacity_];

    out_frame.timestamp = slot.timestamp;
    out_frame.frame_count = slot.frame_count;
    out_frame.sample_count = slot.sample_count;
    out_frame.data_size = slot.data_size;

    // Ensure out_frame has enough room
    if (out_frame.data.size() < slot.data_size) {
        out_frame.data.resize(slot.data_size);
    }

    std::memcpy(out_frame.data.data(), slot.data.data(), slot.data_size);

    head_.store(h + 1, std::memory_order_release);
    return true;
}

size_t RingBuffer::GetSize() const {
    size_t h = head_.load(std::memory_order_acquire);
    size_t t = tail_.load(std::memory_order_acquire);
    return (t >= h) ? (t - h) : 0;
}

float RingBuffer::GetFillPercentage() const {
    if (capacity_ == 0) return 0.0f;
    return (static_cast<float>(GetSize()) / static_cast<float>(capacity_)) * 100.0f;
}

void RingBuffer::WaitForData(std::chrono::milliseconds timeout) {
    if (GetSize() > 0 || woken_.load(std::memory_order_acquire)) return;
    std::unique_lock<std::mutex> lock(wait_mutex_);
    wait_cv_.wait_for(lock, timeout, [this]() {
        return GetSize() > 0 || woken_.load(std::memory_order_acquire);
    });
}

void RingBuffer::Wake() {
    {
        std::lock_guard<std::mutex> lock(wait_mutex_);
        woken_.store(true, std::memory_order_release);
    }
    wait_cv_.notify_all();
}

void RingBuffer::Clear() {
    // Reset indices to empty
    woken_.store(false, std::memory_order_release);
    size_t t = tail_.load(std::memory_order_relaxed);
    head_.store(t, std::memory_order_release);
}

} // namespace audiostream::audio
