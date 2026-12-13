#pragma once

#include "core/interfaces/iaudio_engine.h"
#include "core/types.h"
#include "audio/audio_format.h"
#include "audio/capture_statistics.h"
#include "audio/device_manager.h"
#include "audio/ring_buffer.h"
#include "audio/capture_session.h"
#include "audio/processing/audio_pipeline.h"
#include "audio/encoder/encoder_worker.h"
#include "network/streaming_manager.h"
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
    std::shared_ptr<processing::PipelineStatistics> GetPipelineStatistics() const override;
    processing::PipelineState GetPipelineState() const override;
    std::shared_ptr<encoder::EncoderStatistics> GetEncoderStatistics() const override;
    encoder::EncoderState GetEncoderState() const override;
    std::shared_ptr<encoder::PacketQueue> GetEncodedPacketQueue() const override;

    std::shared_ptr<network::NetworkStatistics> GetNetworkStatistics() const override;
    network::NetworkState GetNetworkState() const override;
    std::shared_ptr<network::ClientManager> GetClientManager() const override;
    std::string GetServerIPAddress() const override;
    uint16_t GetNetworkPort() const override;

    std::string GetTransportMode() const override;
    bool IsUsbEnabled() const override;
    bool HasAuthorizedUsbDevice() const override;
    uint16_t GetUsbPort() const override;
    size_t GetUsbClientCount() const override;
    std::string GetUsbStatusSummary() const override;
    std::string GetUsbDeviceDisplayName() const override;
    std::string GetUsbDeviceDetailsText() const override;
    void RefreshUsbStatus() override;

    AudioFormat GetCaptureFormat() const override;
    std::shared_ptr<RingBuffer> GetRingBuffer() const override;
    std::vector<AudioDeviceInfo> EnumerateDevices() override;
    bool SelectDevice(const std::wstring& deviceId) override;

    // Direct configuration setters
    void SetBufferSizeMs(int bufferSizeMs);
    void SetEncoderConfig(const core::EncoderConfig& config);
    void SetNetworkConfig(const core::NetworkConfig& config);
    void SetUsbConfig(const core::UsbConfig& config);
    void SetServerName(const std::string& serverName);
    bool SetBitrateLive(int bitrateBps);

private:
    std::shared_ptr<logger::Logger>            logger_;
    std::shared_ptr<DeviceManager>             device_manager_;
    std::shared_ptr<RingBuffer>                ring_buffer_;
    std::shared_ptr<CaptureStatistics>        statistics_;
    std::shared_ptr<CaptureSession>           capture_session_;
    std::shared_ptr<processing::AudioPipeline> pipeline_;
    std::shared_ptr<encoder::EncoderWorker>    encoder_worker_;
    std::shared_ptr<network::UsbDeviceBridge>  usb_bridge_;
    std::shared_ptr<network::StreamingManager> streaming_manager_;

    std::wstring        selected_device_id_ = L"default";
    int                 buffer_size_ms_     = 20;
    core::EncoderConfig encoder_config_{};
    core::NetworkConfig network_config_{};
    core::UsbConfig     usb_config_{};
    std::string         server_name_        = "AudioStream Server";
    bool                initialized_        = false;
};

} // namespace audiostream::audio
