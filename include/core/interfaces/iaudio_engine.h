#pragma once

#include "audio/audio_format.h"
#include "audio/capture_statistics.h"
#include "audio/device_manager.h"
#include "audio/processing/pipeline_statistics.h"
#include "audio/processing/audio_pipeline.h"
#include "audio/encoder/encoder_statistics.h"
#include "audio/encoder/encoder_worker.h"
#include "audio/encoder/packet_queue.h"
#include "network/network_statistics.h"
#include "network/client_manager.h"
#include "network/streaming_manager.h"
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
    virtual std::shared_ptr<audio::processing::PipelineStatistics> GetPipelineStatistics() const = 0;
    virtual audio::processing::PipelineState GetPipelineState() const = 0;
    virtual std::shared_ptr<audio::encoder::EncoderStatistics> GetEncoderStatistics() const = 0;
    virtual audio::encoder::EncoderState GetEncoderState() const = 0;
    virtual std::shared_ptr<audio::encoder::PacketQueue> GetEncodedPacketQueue() const = 0;

    virtual std::shared_ptr<network::NetworkStatistics> GetNetworkStatistics() const = 0;
    virtual network::NetworkState GetNetworkState() const = 0;
    virtual std::shared_ptr<network::ClientManager> GetClientManager() const = 0;
    virtual std::string GetServerIPAddress() const = 0;
    virtual uint16_t GetNetworkPort() const = 0;

    virtual std::string GetTransportMode() const = 0;
    virtual bool IsUsbEnabled() const = 0;
    virtual bool HasAuthorizedUsbDevice() const = 0;
    virtual uint16_t GetUsbPort() const = 0;
    virtual size_t GetUsbClientCount() const = 0;
    virtual std::string GetUsbStatusSummary() const = 0;
    virtual std::string GetUsbDeviceDisplayName() const = 0;
    virtual std::string GetUsbDeviceDetailsText() const = 0;
    virtual void RefreshUsbStatus() = 0;

    virtual audio::AudioFormat GetCaptureFormat() const = 0;
    virtual std::shared_ptr<audio::RingBuffer> GetRingBuffer() const = 0;
    virtual std::vector<audio::AudioDeviceInfo> EnumerateDevices() = 0;
    virtual bool SelectDevice(const std::wstring& deviceId) = 0;
};

} // namespace audiostream::core
