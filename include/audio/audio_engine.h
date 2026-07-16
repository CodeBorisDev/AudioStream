#pragma once

#include "core/interfaces/iaudio_engine.h"
#include "audio/audio_format.h"
#include "audio/capture_statistics.h"
#include "audio/device_manager.h"
#include "audio/ring_buffer.h"
#include "audio/capture_session.h"
#include <memory>
#include <vector>
#include <string>

namespace audiostream::logger { class Logger; }

namespace audiostream::audio {

class AudioEngine : public core::IAudioEngine {
public:
    explicit AudioEngine(std::shared_ptr<logger::Logger> logger);
    ~AudioEngine() override;

    // IAudioEngine implementation
    bool Initialize() override;
    bool StartCapture() override;
    void StopCapture() override;
    void Shutdown() override;
    bool IsCapturing() const override;

    std::shared_ptr<CaptureStatistics> GetStatistics() const override;
    AudioFormat GetCaptureFormat() const override;
    std::shared_ptr<RingBuffer> GetRingBuffer() const override;
    std::vector<AudioDeviceInfo> EnumerateDevices() override;
    bool SelectDevice(const std::wstring& deviceId) override;

    // Direct configuration setters
    void SetBufferSizeMs(int bufferSizeMs);

private:
    std::shared_ptr<logger::Logger> logger_;
    std::shared_ptr<DeviceManager> device_manager_;
    std::shared_ptr<RingBuffer> ring_buffer_;
    std::shared_ptr<CaptureStatistics> statistics_;
    std::shared_ptr<CaptureSession> capture_session_;

    std::wstring selected_device_id_ = L"default";
    int buffer_size_ms_ = 20;
    bool initialized_ = false;
};

} // namespace audiostream::audio
