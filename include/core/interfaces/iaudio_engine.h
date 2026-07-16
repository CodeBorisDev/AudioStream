#pragma once
#include "audio/audio_format.h"
#include "audio/capture_statistics.h"
#include "audio/device_manager.h"
#include <memory>
#include <vector>
#include <string>

namespace audiostream::audio {
    class RingBuffer;
}

namespace audiostream::core {

class IAudioEngine {
public:
    virtual ~IAudioEngine() = default;

    virtual bool Initialize() = 0;
    virtual bool StartCapture() = 0;
    virtual void StopCapture() = 0;
    virtual void Shutdown() = 0;
    virtual bool IsCapturing() const = 0;

    virtual std::shared_ptr<audio::CaptureStatistics> GetStatistics() const = 0;
    virtual audio::AudioFormat GetCaptureFormat() const = 0;
    virtual std::shared_ptr<audio::RingBuffer> GetRingBuffer() const = 0;
    virtual std::vector<audio::AudioDeviceInfo> EnumerateDevices() = 0;
    virtual bool SelectDevice(const std::wstring& deviceId) = 0;
};

} // namespace audiostream::core
