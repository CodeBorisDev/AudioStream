#include "core/core_engine.h"
#include "core/state_manager.h"
#include "core/diagnostics_manager.h"
#include "core/performance_timer.h"
#include "core/clock.h"
#include "logger/logger.h"
#include "config/config_manager.h"

namespace audiostream::core {

CoreEngine::CoreEngine(
    std::shared_ptr<logger::Logger>        logger,
    std::shared_ptr<config::ConfigManager> config,
    std::shared_ptr<StateManager>          stateManager,
    std::shared_ptr<DiagnosticsManager>    diagnosticsManager
)
    : logger_(std::move(logger)),
      config_(std::move(config)),
      state_manager_(std::move(stateManager)),
      diagnostics_manager_(std::move(diagnosticsManager)),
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

    // TODO Phase 3: Start AudioEngine
    // TODO Phase 3: Start NetworkEngine
    // TODO Phase 3: Start DiscoveryService

    state_manager_->SetState(AppState::Running);
    running_ = true;
    if (logger_) logger_->Info("[Core] CoreEngine running.");
    return true;
}

void CoreEngine::Stop() {
    if (!running_) return;

    if (logger_) logger_->Info("[Core] Stopping CoreEngine...");
    state_manager_->SetState(AppState::Stopping);

    // TODO Phase 3: Stop AudioEngine
    // TODO Phase 3: Stop NetworkEngine
    // TODO Phase 3: Stop DiscoveryService

    running_ = false;
    state_manager_->SetState(AppState::Stopped);
    if (logger_) logger_->Info("[Core] CoreEngine stopped.");
}

void CoreEngine::Shutdown() {
    if (!initialized_) return;

    Stop();

    if (logger_) logger_->Info("[Core] CoreEngine shutdown complete.");
    initialized_ = false;
}

void CoreEngine::Update() {
    if (!running_) return;
    engine_clock_->Tick();
    // TODO Phase 3: Tick AudioEngine, NetworkEngine, statistics
}

const StateManager& CoreEngine::GetStateManager() const {
    return *state_manager_;
}

const DiagnosticsManager& CoreEngine::GetDiagnosticsManager() const {
    return *diagnostics_manager_;
}

} // namespace audiostream::core
