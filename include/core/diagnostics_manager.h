#pragma once

#include <string>
#include <memory>
#include <chrono>
#include <mutex>
#include <cstdint>

namespace audiostream::core {

class StateManager;
class IAudioEngine;

struct DiagnosticsInfo {
    double      uptime_seconds;
    std::string app_state;
    int         connected_clients;
    size_t      memory_usage_bytes;
    std::string app_version;
    int         build_number;

    double      cpu_usage_percent;
    uint64_t    packets_sent;
    uint64_t    packets_lost;
};

class DiagnosticsManager {
public:
    explicit DiagnosticsManager(std::shared_ptr<StateManager> stateManager);
    ~DiagnosticsManager() = default;

    void SetAudioEngine(std::shared_ptr<IAudioEngine> audioEngine);
    DiagnosticsInfo GetDiagnostics() const;

private:
    std::shared_ptr<StateManager>         state_manager_;
    std::weak_ptr<IAudioEngine>           audio_engine_;
    std::chrono::steady_clock::time_point start_time_;

    mutable std::mutex                    cpu_mutex_;
    mutable uint64_t                      last_cpu_sys_time_{0};
    mutable uint64_t                      last_cpu_proc_time_{0};
    mutable double                        last_cpu_percent_{0.0};
    mutable int                           num_processors_{1};
};

} // namespace audiostream::core
