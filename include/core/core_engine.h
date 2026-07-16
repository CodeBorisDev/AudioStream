#pragma once

#include <memory>

namespace audiostream::logger  { class Logger; }
namespace audiostream::config  { class ConfigManager; }

namespace audiostream::core {

class StateManager;
class DiagnosticsManager;
class PerformanceTimer;
class Clock;
class IAudioEngine;

class CoreEngine {
public:
    CoreEngine(
        std::shared_ptr<logger::Logger>        logger,
        std::shared_ptr<config::ConfigManager> config,
        std::shared_ptr<StateManager>          stateManager,
        std::shared_ptr<DiagnosticsManager>    diagnosticsManager,
        std::shared_ptr<IAudioEngine>          audioEngine = nullptr
    );
    ~CoreEngine();

    // ── Lifecycle ─────────────────────────────────────────────────────────────
    bool Initialize();
    bool Start();
    void Stop();
    void Shutdown();

    // ── Main update tick (called from application loop) ────────────────────────
    void Update();

    // ── Accessors ─────────────────────────────────────────────────────────────
    const StateManager&       GetStateManager()       const;
    const DiagnosticsManager& GetDiagnosticsManager() const;
    std::shared_ptr<IAudioEngine> GetAudioEngine()    const;

private:
    std::shared_ptr<logger::Logger>        logger_;
    std::shared_ptr<config::ConfigManager> config_;
    std::shared_ptr<StateManager>          state_manager_;
    std::shared_ptr<DiagnosticsManager>    diagnostics_manager_;
    std::shared_ptr<IAudioEngine>          audio_engine_;
    std::unique_ptr<PerformanceTimer>      init_timer_;
    std::unique_ptr<Clock>                 engine_clock_;

    bool initialized_ = false;
    bool running_     = false;
};

} // namespace audiostream::core
