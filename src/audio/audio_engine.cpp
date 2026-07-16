#include "audio/audio_engine.h"
#include "logger/logger.h"
#include "utils/helpers.h"

namespace audiostream::audio {

AudioEngine::AudioEngine(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    
    // SPSC Pre-allocated buffers
    // 250 slots (~5 seconds of 20ms frame blocks)
    // 128KB max frame size (supports extreme formats up to 192kHz 8ch float)
    ring_buffer_ = std::make_shared<RingBuffer>(250, 131072);
    statistics_ = std::make_shared<CaptureStatistics>();
    
    device_manager_ = std::make_shared<DeviceManager>(logger_);
    capture_session_ = std::make_shared<CaptureSession>(logger_, ring_buffer_, statistics_);
}

AudioEngine::~AudioEngine() {
    Shutdown();
}

bool AudioEngine::Initialize() {
    if (initialized_) return true;

    if (logger_) {
        logger_->Info("[AudioEngine] Initializing Audio Engine subsystem...");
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
        logger_->Info("[AudioEngine] Starting audio capture session...");
    }

    // Reset ring buffer and statistics
    ring_buffer_->Clear();
    statistics_->Reset();

    // Start WASAPI loopback capture
    if (!capture_session_->Start(selected_device_id_, buffer_size_ms_)) {
        if (logger_) logger_->Error("[AudioEngine] Failed to start WASAPI CaptureSession.");
        return false;
    }

    if (logger_) {
        logger_->Info("[AudioEngine] Audio capture session started.");
    }
    return true;
}

void AudioEngine::StopCapture() {
    if (!IsCapturing()) return;

    if (logger_) {
        logger_->Info("[AudioEngine] Stopping audio capture session...");
    }

    capture_session_->Stop();

    if (logger_) {
        logger_->Info("[AudioEngine] Audio capture session stopped.");
    }
}

void AudioEngine::Shutdown() {
    if (!initialized_) return;

    StopCapture();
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

} // namespace audiostream::audio
