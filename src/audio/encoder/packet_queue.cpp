#include "audio/encoder/packet_queue.h"

namespace audiostream::audio::encoder {

PacketQueue::PacketQueue(size_t capacity)
    : capacity_(capacity) {
    buffer_.resize(capacity_ + 1);
}

bool PacketQueue::Push(const EncodedPacket& packet) {
    size_t currentTail = tail_.load(std::memory_order_relaxed);
    size_t nextTail    = (currentTail + 1) % (capacity_ + 1);

    if (nextTail == head_.load(std::memory_order_acquire)) {
        return false; // Queue is full
    }

    buffer_[currentTail] = packet;
    tail_.store(nextTail, std::memory_order_release);
    wait_cv_.notify_one();
    return true;
}

bool PacketQueue::Pop(EncodedPacket& outPacket) {
    size_t currentHead = head_.load(std::memory_order_relaxed);

    if (currentHead == tail_.load(std::memory_order_acquire)) {
        return false; // Queue is empty
    }

    outPacket = std::move(buffer_[currentHead]);
    head_.store((currentHead + 1) % (capacity_ + 1), std::memory_order_release);
    return true;
}

void PacketQueue::WaitForData(std::chrono::milliseconds timeout) {
    if (!IsEmpty() || woken_.load(std::memory_order_acquire)) return;
    std::unique_lock<std::mutex> lock(wait_mutex_);
    wait_cv_.wait_for(lock, timeout, [this]() {
        return !IsEmpty() || woken_.load(std::memory_order_acquire);
    });
}

void PacketQueue::Wake() {
    {
        std::lock_guard<std::mutex> lock(wait_mutex_);
        woken_.store(true, std::memory_order_release);
    }
    wait_cv_.notify_all();
}

void PacketQueue::Clear() {
    woken_.store(false, std::memory_order_release);
    size_t currentTail = tail_.load(std::memory_order_relaxed);
    head_.store(currentTail, std::memory_order_release);
}

size_t PacketQueue::GetCapacity() const {
    return capacity_;
}

size_t PacketQueue::GetSize() const {
    size_t h = head_.load(std::memory_order_relaxed);
    size_t t = tail_.load(std::memory_order_relaxed);

    if (t >= h) {
        return t - h;
    }
    return (capacity_ + 1) - (h - t);
}

size_t PacketQueue::GetAvailableSlots() const {
    size_t sz = GetSize();
    return (sz <= capacity_) ? (capacity_ - sz) : 0;
}

bool PacketQueue::IsEmpty() const {
    return GetSize() == 0;
}

bool PacketQueue::IsFull() const {
    return GetSize() >= capacity_;
}

} // namespace audiostream::audio::encoder
