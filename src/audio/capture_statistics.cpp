#include "audio/capture_statistics.h"

namespace audiostream::audio {

CaptureStatistics::CaptureStatistics() {
    Reset();
}

void CaptureStatistics::Reset() {
    is_capturing_.store(false);
    frames_captured_.store(0);
    frames_dropped_.store(0);
    silent_frames_.store(0);
    buffer_fill_pct_.store(0.0f);
    capture_duration_seconds_.store(0.0);
    sample_rate_.store(0);
    channels_.store(0);

    std::lock_guard<std::mutex> lock(device_mutex_);
    device_name_ = L"None";
}

void CaptureStatistics::SetCapturing(bool capturing) {
    is_capturing_.store(capturing, std::memory_order_relaxed);
}

void CaptureStatistics::IncrementFramesCaptured(uint64_t count) {
    frames_captured_.fetch_add(count, std::memory_order_relaxed);
}

void CaptureStatistics::IncrementFramesDropped(uint64_t count) {
    frames_dropped_.fetch_add(count, std::memory_order_relaxed);
}

void CaptureStatistics::IncrementSilentFrames(uint64_t count) {
    silent_frames_.fetch_add(count, std::memory_order_relaxed);
}

void CaptureStatistics::SetBufferFillPercentage(float pct) {
    buffer_fill_pct_.store(pct, std::memory_order_relaxed);
}

void CaptureStatistics::SetCaptureDurationSeconds(double sec) {
    capture_duration_seconds_.store(sec, std::memory_order_relaxed);
}

void CaptureStatistics::SetSampleRate(uint32_t rate) {
    sample_rate_.store(rate, std::memory_order_relaxed);
}

void CaptureStatistics::SetChannels(uint32_t count) {
    channels_.store(count, std::memory_order_relaxed);
}

void CaptureStatistics::SetDeviceName(const std::wstring& name) {
    std::lock_guard<std::mutex> lock(device_mutex_);
    device_name_ = name;
}

void CaptureStatistics::UpdateRates(double elapsedSecs) {
    if (elapsedSecs <= 0.0) return;
    uint64_t currentFrames = frames_captured_.load(std::memory_order_relaxed);
    double fps = static_cast<double>(currentFrames - last_frames_) / elapsedSecs;
    fps_.store(fps, std::memory_order_relaxed);
    last_frames_ = currentFrames;
}

bool CaptureStatistics::IsCapturing() const {
    return is_capturing_.load(std::memory_order_relaxed);
}

double CaptureStatistics::GetFps() const {
    return fps_.load(std::memory_order_relaxed);
}

uint64_t CaptureStatistics::GetFramesCaptured() const {
    return frames_captured_.load(std::memory_order_relaxed);
}

uint64_t CaptureStatistics::GetFramesDropped() const {
    return frames_dropped_.load(std::memory_order_relaxed);
}

uint64_t CaptureStatistics::GetSilentFrames() const {
    return silent_frames_.load(std::memory_order_relaxed);
}

float CaptureStatistics::GetBufferFillPercentage() const {
    return buffer_fill_pct_.load(std::memory_order_relaxed);
}

double CaptureStatistics::GetCaptureDurationSeconds() const {
    return capture_duration_seconds_.load(std::memory_order_relaxed);
}

uint32_t CaptureStatistics::GetSampleRate() const {
    return sample_rate_.load(std::memory_order_relaxed);
}

uint32_t CaptureStatistics::GetChannels() const {
    return channels_.load(std::memory_order_relaxed);
}

std::wstring CaptureStatistics::GetDeviceName() const {
    std::lock_guard<std::mutex> lock(device_mutex_);
    return device_name_;
}

} // namespace audiostream::audio
