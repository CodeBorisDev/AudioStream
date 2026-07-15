#pragma once

#include "core/types.h"
#include <vector>
#include <memory>

namespace audiostream::core {

// Base interface for subsystems requiring explicit lifecycle management
class IInitializable {
public:
    virtual ~IInitializable() = default;
    virtual bool Initialize() = 0;
    virtual void Shutdown() = 0;
};

// TODO: Phase 2 - WASAPI Audio Capturer interface
class IAudioCapture : public IInitializable {
public:
    virtual ~IAudioCapture() = default;
    
    // Abstract interface for starting and stopping loopback recording
    virtual bool StartCapture() = 0;
    virtual void StopCapture() = 0;
    virtual bool IsCapturing() const = 0;
};

// TODO: Phase 3 - UDP Streaming Socket interface
class INetworkSender : public IInitializable {
public:
    virtual ~INetworkSender() = default;
    
    // Send audio packet asynchronously to downstream client devices
    virtual bool SendPacket(const std::vector<uint8_t>& packet) = 0;
    virtual void BroadcastDiscoveryBeacon() = 0;
    virtual int GetConnectedClientsCount() const = 0;
};

} // namespace audiostream::core
