#pragma once

#include <atomic>
#include <string>
#include <mutex>

namespace audiostream::audio {

class CaptureStatistics {
public:
    CaptureStatistics();
    ~CaptureStatistics() = default;

    CaptureStatistics(const CaptureStatistics&) = delete;
    CaptureStatistics& operator=(const CaptureStatistics&) = delete;

    void Reset();

    // Setters
    void SetCapturing(bool capturing);
    void IncrementFramesCaptured(uint64_t count = 1);
    void IncrementFramesDropped(uint64_t count = 1);
    void IncrementSilentFrames(uint64_t count = 1);
    void SetBufferFillPercentage(float pct);
    void SetCaptureDurationSeconds(double sec);
    void SetSampleRate(uint32_t rate);
    void SetChannels(uint32_t count);
    void SetDeviceName(const std::wstring& name);

    void UpdateRates(double elapsedSecs);

    // Getters (Thread-safe)
    bool IsCapturing() const;
    double GetFps() const;
    uint64_t GetFramesCaptured() const;
    uint64_t GetFramesDropped() const;
    uint64_t GetSilentFrames() const;
    float GetBufferFillPercentage() const;
    double GetCaptureDurationSeconds() const;
    uint32_t GetSampleRate() const;
    uint32_t GetChannels() const;
    std::wstring GetDeviceName() const;

private:
    std::atomic<bool>     is_capturing_{false};
    std::atomic<uint64_t> frames_captured_{0};
    std::atomic<uint64_t> frames_dropped_{0};
    std::atomic<uint64_t> silent_frames_{0};
    std::atomic<float>    buffer_fill_pct_{0.0f};
    std::atomic<double>   capture_duration_seconds_{0.0};
    std::atomic<uint32_t> sample_rate_{0};
    std::atomic<uint32_t> channels_{0};
    std::atomic<double>   fps_{0.0};
    uint64_t              last_frames_{0};

    mutable std::mutex    device_mutex_;
    std::wstring          device_name_;
};

} // namespace audiostream::audio
