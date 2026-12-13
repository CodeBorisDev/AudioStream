#include "audio/processing/audio_frame_queue.h"

namespace audiostream::audio::processing {

AudioFrameQueue::AudioFrameQueue(size_t capacity)
    : capacity_(capacity) {
    buffer_.resize(capacity_ + 1);
}

bool AudioFrameQueue::Push(const PCMFrame& frame) {
    size_t currentTail = tail_.load(std::memory_order_relaxed);
    size_t nextTail    = (currentTail + 1) % (capacity_ + 1);

    if (nextTail == head_.load(std::memory_order_acquire)) {
        return false; // Queue is full
    }

    buffer_[currentTail] = frame; // Copy frame (vector inside frame preserves capacity)
    tail_.store(nextTail, std::memory_order_release);
    wait_cv_.notify_one();
    return true;
}

bool AudioFrameQueue::Pop(PCMFrame& outFrame) {
    size_t currentHead = head_.load(std::memory_order_relaxed);

    if (currentHead == tail_.load(std::memory_order_acquire)) {
        return false; // Queue is empty
    }

    outFrame = std::move(buffer_[currentHead]);
    head_.store((currentHead + 1) % (capacity_ + 1), std::memory_order_release);
    return true;
}

void AudioFrameQueue::WaitForData(std::chrono::milliseconds timeout) {
    if (!IsEmpty() || woken_.load(std::memory_order_acquire)) return;
    std::unique_lock<std::mutex> lock(wait_mutex_);
    wait_cv_.wait_for(lock, timeout, [this]() {
        return !IsEmpty() || woken_.load(std::memory_order_acquire);
    });
}

void AudioFrameQueue::Wake() {
    {
        std::lock_guard<std::mutex> lock(wait_mutex_);
        woken_.store(true, std::memory_order_release);
    }
    wait_cv_.notify_all();
}

void AudioFrameQueue::Clear() {
    woken_.store(false, std::memory_order_release);
    size_t currentTail = tail_.load(std::memory_order_relaxed);
    head_.store(currentTail, std::memory_order_release);
}

size_t AudioFrameQueue::GetCapacity() const {
    return capacity_;
}

size_t AudioFrameQueue::GetSize() const {
    size_t h = head_.load(std::memory_order_relaxed);
    size_t t = tail_.load(std::memory_order_relaxed);

    if (t >= h) {
        return t - h;
    }
    return (capacity_ + 1) - (h - t);
}

size_t AudioFrameQueue::GetAvailableSlots() const {
    size_t sz = GetSize();
    return (sz <= capacity_) ? (capacity_ - sz) : 0;
}

bool AudioFrameQueue::IsEmpty() const {
    return GetSize() == 0;
}

bool AudioFrameQueue::IsFull() const {
    return GetSize() >= capacity_;
}

} // namespace audiostream::audio::processing
