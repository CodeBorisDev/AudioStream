#pragma once

#include <string>
#include <memory>
#include <chrono>

namespace audiostream::core {

class StateManager;

struct DiagnosticsInfo {
    double      uptime_seconds;
    std::string app_state;
    int         connected_clients;
    size_t      memory_usage_bytes;
    std::string app_version;
    int         build_number;

    // TODO placeholders:
    double      cpu_usage_percent;   // TODO Phase 3
    uint64_t    packets_sent;        // TODO Phase 3
    uint64_t    packets_lost;        // TODO Phase 3
};

class DiagnosticsManager {
public:
    explicit DiagnosticsManager(std::shared_ptr<StateManager> stateManager);
    ~DiagnosticsManager() = default;

    DiagnosticsInfo GetDiagnostics() const;

private:
    std::shared_ptr<StateManager> state_manager_;
    std::chrono::steady_clock::time_point start_time_;
};

} // namespace audiostream::core
