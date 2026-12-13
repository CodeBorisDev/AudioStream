#include "audio/audio_engine.h"
#include "logger/logger.h"
#include "utils/helpers.h"

namespace audiostream::audio {

AudioEngine::AudioEngine(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    
    // SPSC Pre-allocated buffers
    // 250 slots (~5 seconds of 20ms frame blocks)
    // 128KB max frame size (supports extreme formats up to 192kHz 8ch float)
    ring_buffer_       = std::make_shared<RingBuffer>(250, 131072);
    statistics_        = std::make_shared<CaptureStatistics>();
    
    device_manager_    = std::make_shared<DeviceManager>(logger_);
    capture_session_   = std::make_shared<CaptureSession>(logger_, ring_buffer_, statistics_);
    pipeline_          = std::make_shared<processing::AudioPipeline>(logger_);
    encoder_worker_    = std::make_shared<encoder::EncoderWorker>(logger_);
    usb_bridge_        = std::make_shared<network::UsbDeviceBridge>(logger_);
    streaming_manager_ = std::make_shared<network::StreamingManager>(logger_);
    streaming_manager_->SetUsbDeviceBridge(usb_bridge_);
}

AudioEngine::~AudioEngine() {
    Shutdown();
}

bool AudioEngine::Initialize() {
    if (initialized_) return true;

    if (logger_) {
        logger_->Info("[AudioEngine] Initializing Audio Engine & Network subsystems...");
    }

    if (!device_manager_->Initialize()) {
        if (logger_) logger_->Error("[AudioEngine] Failed to initialize DeviceManager.");
        return false;
    }

    // Set callback for default device change notifications
    device_manager_->SetDeviceChangeCallback([this](const std::wstring& /*newDefaultId*/) {
        if (logger_) {
            logger_->Info("[AudioEngine] Default playback device changed notification received.");
        }
        
        // If we are currently capturing on "default", we must restart the capture session
        if (selected_device_id_ == L"default" && IsCapturing()) {
            if (logger_) {
                logger_->Info("[AudioEngine] Restarting capture session on new default device...");
            }
            StopCapture();
            StartCapture();
        }
    });

    if (usb_bridge_) {
        usb_bridge_->Initialize(usb_config_);
        usb_bridge_->StartMonitor();
    }

    initialized_ = true;
    if (logger_) {
        logger_->Info("[AudioEngine] Subsystem initialized successfully.");
    }
    return true;
}

bool AudioEngine::StartCapture() {
    if (!initialized_) {
        if (logger_) logger_->Error("[AudioEngine] Cannot start capture: subsystem not initialized.");
        return false;
    }

    if (IsCapturing()) return true;

    if (logger_) {
        logger_->Info("[AudioEngine] Starting audio capture, processing pipeline, Opus encoder & UDP network streaming...");
    }

    // Reset ring buffer and capture statistics
    ring_buffer_->Clear();
    statistics_->Reset();

    // 1. Start WASAPI loopback capture session
    if (!capture_session_->Start(selected_device_id_, buffer_size_ms_)) {
        if (logger_) logger_->Error("[AudioEngine] Failed to start WASAPI CaptureSession.");
        return false;
    }

    AudioFormat format = capture_session_->GetCaptureFormat();

    // 2. Initialize and start Audio Processing Pipeline
    if (pipeline_) {
        pipeline_->Initialize(format);
        if (!pipeline_->Start(ring_buffer_)) {
            if (logger_) logger_->Error("[AudioEngine] Failed to start AudioPipeline worker thread.");
            capture_session_->Stop();
            return false;
        }
    }

    // 3. Initialize and start Opus Encoder Worker using configured EncoderConfig
    if (encoder_worker_ && pipeline_) {
        if (!encoder_worker_->Initialize(format, encoder_config_)) {
            if (logger_) logger_->Error("[AudioEngine] Failed to initialize EncoderWorker.");
            if (pipeline_) pipeline_->Stop();
            capture_session_->Stop();
            return false;
        }
        if (!encoder_worker_->Start(pipeline_->GetOutputQueue())) {
            if (logger_) logger_->Error("[AudioEngine] Failed to start EncoderWorker thread.");
            if (pipeline_) pipeline_->Stop();
            capture_session_->Stop();
            return false;
        }
    }

    // 4. Initialize and start Streaming Network Manager (UDP + USB Direct TCP) using configured settings
    if (streaming_manager_ && encoder_worker_) {
        streaming_manager_->Initialize(network_config_, usb_config_, server_name_);
        if (!streaming_manager_->Start(encoder_worker_->GetPacketQueue())) {
            if (logger_) logger_->Error("[AudioEngine] Failed to start StreamingManager threads.");
            if (encoder_worker_) encoder_worker_->Stop();
            if (pipeline_) pipeline_->Stop();
            capture_session_->Stop();
            return false;
        }
    }

    if (logger_) {
        logger_->Info("[AudioEngine] Audio capture session, pipeline, Opus encoder & UDP streaming started successfully.");
    }
    return true;
}

void AudioEngine::StopCapture() {
    if (!IsCapturing()) return;

    if (logger_) {
        logger_->Info("[AudioEngine] Stopping audio capture, pipeline, Opus encoder & UDP network streaming...");
    }

    // Stop WASAPI loopback capture
    capture_session_->Stop();

    // Stop Audio Processing Pipeline
    if (pipeline_) {
        pipeline_->Stop();
    }

    // Stop Opus Encoder Worker
    if (encoder_worker_) {
        encoder_worker_->Stop();
    }

    // Stop Streaming Network Manager
    if (streaming_manager_) {
        streaming_manager_->Stop();
    }

    if (logger_) {
        logger_->Info("[AudioEngine] Audio capture, pipeline, Opus encoder & streaming stopped cleanly.");
    }
}

void AudioEngine::Shutdown() {
    if (!initialized_) return;

    StopCapture();
    if (usb_bridge_) {
        usb_bridge_->StopMonitor();
    }
    device_manager_->Shutdown();

    initialized_ = false;
    if (logger_) {
        logger_->Info("[AudioEngine] Subsystem shutdown completed.");
    }
}

bool AudioEngine::IsCapturing() const {
    return capture_session_->IsRunning();
}

std::shared_ptr<CaptureStatistics> AudioEngine::GetStatistics() const {
    return statistics_;
}

std::shared_ptr<processing::PipelineStatistics> AudioEngine::GetPipelineStatistics() const {
    return pipeline_ ? pipeline_->GetStatistics() : nullptr;
}

processing::PipelineState AudioEngine::GetPipelineState() const {
    return pipeline_ ? pipeline_->GetState() : processing::PipelineState::Idle;
}

std::shared_ptr<encoder::EncoderStatistics> AudioEngine::GetEncoderStatistics() const {
    return encoder_worker_ ? encoder_worker_->GetStatistics() : nullptr;
}

encoder::EncoderState AudioEngine::GetEncoderState() const {
    return encoder_worker_ ? encoder_worker_->GetState() : encoder::EncoderState::Idle;
}

std::shared_ptr<encoder::PacketQueue> AudioEngine::GetEncodedPacketQueue() const {
    return encoder_worker_ ? encoder_worker_->GetPacketQueue() : nullptr;
}

std::shared_ptr<network::NetworkStatistics> AudioEngine::GetNetworkStatistics() const {
    return streaming_manager_ ? streaming_manager_->GetStatistics() : nullptr;
}

network::NetworkState AudioEngine::GetNetworkState() const {
    return streaming_manager_ ? streaming_manager_->GetState() : network::NetworkState::Idle;
}

std::shared_ptr<network::ClientManager> AudioEngine::GetClientManager() const {
    return streaming_manager_ ? streaming_manager_->GetClientManager() : nullptr;
}

std::string AudioEngine::GetServerIPAddress() const {
    return streaming_manager_ ? streaming_manager_->GetServerIPAddress() : "127.0.0.1";
}

uint16_t AudioEngine::GetNetworkPort() const {
    return streaming_manager_ ? streaming_manager_->GetPort() : static_cast<uint16_t>(network_config_.port);
}

std::string AudioEngine::GetTransportMode() const {
    return usb_config_.transport_mode;
}

bool AudioEngine::IsUsbEnabled() const {
    return usb_config_.transport_mode != "udp" && usb_config_.enabled;
}

bool AudioEngine::HasAuthorizedUsbDevice() const {
    return usb_bridge_ ? usb_bridge_->HasAuthorizedUsbDevice() : false;
}

uint16_t AudioEngine::GetUsbPort() const {
    return streaming_manager_ ? streaming_manager_->GetUsbPort() : static_cast<uint16_t>(usb_config_.port);
}

size_t AudioEngine::GetUsbClientCount() const {
    return streaming_manager_ ? streaming_manager_->GetUsbClientCount() : 0;
}

std::string AudioEngine::GetUsbStatusSummary() const {
    if (usb_config_.transport_mode == "udp") return "Disabled (UDP Mode)";
    return usb_bridge_ ? usb_bridge_->GetStatusSummary() : "Idle";
}

std::string AudioEngine::GetUsbDeviceDisplayName() const {
    return usb_bridge_ ? usb_bridge_->GetDeviceDisplayName() : "None";
}

std::string AudioEngine::GetUsbDeviceDetailsText() const {
    return usb_bridge_ ? usb_bridge_->GetDeviceDetailsText() : "No USB device detected";
}

void AudioEngine::RefreshUsbStatus() {
    if (usb_bridge_) {
        usb_bridge_->PollDevices();
    }
}

AudioFormat AudioEngine::GetCaptureFormat() const {
    return capture_session_->GetCaptureFormat();
}

std::shared_ptr<RingBuffer> AudioEngine::GetRingBuffer() const {
    return ring_buffer_;
}

std::vector<AudioDeviceInfo> AudioEngine::EnumerateDevices() {
    return device_manager_->EnumerateDevices();
}

bool AudioEngine::SelectDevice(const std::wstring& deviceId) {
    if (IsCapturing()) {
        if (logger_) {
            logger_->Warn("[AudioEngine] Cannot change device while capturing. Stop capture first.");
        }
        return false;
    }
    selected_device_id_ = deviceId;
    if (logger_) {
        logger_->Info("[AudioEngine] Preferred device changed to: " + utils::ToNarrowString(deviceId));
    }
    return true;
}

void AudioEngine::SetBufferSizeMs(int bufferSizeMs) {
    buffer_size_ms_ = bufferSizeMs;
}

void AudioEngine::SetEncoderConfig(const core::EncoderConfig& config) {
    encoder_config_ = config;
}

void AudioEngine::SetNetworkConfig(const core::NetworkConfig& config) {
    network_config_ = config;
}

void AudioEngine::SetUsbConfig(const core::UsbConfig& config) {
    usb_config_ = config;
    if (usb_bridge_) {
        usb_bridge_->Initialize(usb_config_);
    }
}

void AudioEngine::SetServerName(const std::string& serverName) {
    if (!serverName.empty()) {
        server_name_ = serverName;
    }
}

bool AudioEngine::SetBitrateLive(int bitrateBps) {
    encoder_config_.bitrate = bitrateBps;
    if (encoder_worker_) {
        return encoder_worker_->SetBitrate(bitrateBps);
    }
    return true;
}

} // namespace audiostream::audio
