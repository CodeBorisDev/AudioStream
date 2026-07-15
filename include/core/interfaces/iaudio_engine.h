#pragma once

namespace audiostream::core {

class IAudioEngine {
public:
    virtual ~IAudioEngine() = default;

    virtual bool Initialize() = 0;
    virtual bool StartCapture() = 0;
    virtual void StopCapture() = 0;
    virtual void Shutdown() = 0;
    virtual bool IsCapturing() const = 0;
};

} // namespace audiostream::core
