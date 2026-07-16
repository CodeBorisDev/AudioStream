#include "core/core_engine.h"
#include "core/state_manager.h"
#include "core/diagnostics_manager.h"
#include "core/performance_timer.h"
#include "core/clock.h"
#include "logger/logger.h"
#include "config/config_manager.h"
#include "core/interfaces/iaudio_engine.h"
#include "utils/helpers.h"
#include "audio/audio_engine.h"

namespace audiostream::core {

CoreEngine::CoreEngine(
    std::shared_ptr<logger::Logger>        logger,
    std::shared_ptr<config::ConfigManager> config,
    std::shared_ptr<StateManager>          stateManager,
    std::shared_ptr<DiagnosticsManager>    diagnosticsManager,
    std::shared_ptr<IAudioEngine>          audioEngine
)
    : logger_(std::move(logger)),
      config_(std::move(config)),
      state_manager_(std::move(stateManager)),
      diagnostics_manager_(std::move(diagnosticsManager)),
      audio_engine_(std::move(audioEngine)),
      init_timer_(std::make_unique<PerformanceTimer>()),
      engine_clock_(std::make_unique<Clock>()) {}

CoreEngine::~CoreEngine() {
    if (initialized_) {
        Shutdown();
    }
}

bool CoreEngine::Initialize() {
    if (initialized_) return true;

    init_timer_->Start();
    if (logger_) logger_->Info("[Core] CoreEngine initializing...");

    state_manager_->SetState(AppState::Stopped);
    engine_clock_->Reset();

    // Initialize AudioEngine if present
    if (audio_engine_) {
        if (config_) {
            auto& audioCfg = config_->GetConfig().audio;
            audio_engine_->SelectDevice(utils::ToWideString(audioCfg.preferred_device));
            
            auto concrete = std::dynamic_pointer_cast<audiostream::audio::AudioEngine>(audio_engine_);
            if (concrete) {
                concrete->SetBufferSizeMs(audioCfg.buffer_size_ms);
            }
        }
        audio_engine_->Initialize();
    }

    init_timer_->Stop();
    if (logger_) {
        logger_->Info("[Core] CoreEngine initialized in "
            + std::to_string(static_cast<int>(init_timer_->GetElapsedMilliseconds()))
            + " ms.");
    }

    initialized_ = true;
    return true;
}

bool CoreEngine::Start() {
    if (!initialized_) {
        if (logger_) logger_->Error("[Core] Cannot start: CoreEngine not initialized.");
        return false;
    }
    if (running_) return true;

    if (logger_) logger_->Info("[Core] Starting CoreEngine...");
    state_manager_->SetState(AppState::Starting);

    engine_clock_->Reset();

    // Start AudioEngine capture if configured to auto-start
    if (audio_engine_) {
        if (config_ && config_->GetConfig().audio.auto_start_capture) {
            if (logger_) logger_->Info("[Core] Auto-starting audio capture session...");
            audio_engine_->StartCapture();
        }
    }

    state_manager_->SetState(AppState::Running);
    running_ = true;
    if (logger_) logger_->Info("[Core] CoreEngine running.");
    return true;
}

void CoreEngine::Stop() {
    if (!running_) return;

    if (logger_) logger_->Info("[Core] Stopping CoreEngine...");
    state_manager_->SetState(AppState::Stopping);

    if (audio_engine_) {
        audio_engine_->StopCapture();
    }

    running_ = false;
    state_manager_->SetState(AppState::Stopped);
    if (logger_) logger_->Info("[Core] CoreEngine stopped.");
}

void CoreEngine::Shutdown() {
    if (!initialized_) return;

    Stop();

    if (audio_engine_) {
        audio_engine_->Shutdown();
    }

    if (logger_) logger_->Info("[Core] CoreEngine shutdown complete.");
    initialized_ = false;
}

void CoreEngine::Update() {
    // Consume (pop & discard) frames from the ring buffer in Phase 3 to
    // demonstrate a healthy capture pipeline (0 drops, 0% fill).
    // In Phase 4, the real Encoder thread will take over this consumer role.
    if (audio_engine_) {
        auto rb = audio_engine_->GetRingBuffer();
        if (rb && audio_engine_->IsCapturing()) {
            audiostream::audio::PCMFrame dummyFrame;
            while (rb->Pop(dummyFrame)) {
                // Discard frames to simulate active encoding consumption
            }
        }
    }

    if (!running_) return;
    engine_clock_->Tick();
}

const StateManager& CoreEngine::GetStateManager() const {
    return *state_manager_;
}

const DiagnosticsManager& CoreEngine::GetDiagnosticsManager() const {
    return *diagnostics_manager_;
}

std::shared_ptr<IAudioEngine> CoreEngine::GetAudioEngine() const {
    return audio_engine_;
}

} // namespace audiostream::core
