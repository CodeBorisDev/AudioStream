#include "core/diagnostics_manager.h"
#include "core/state_manager.h"
#include "core/version.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

namespace audiostream::core {

DiagnosticsManager::DiagnosticsManager(std::shared_ptr<StateManager> stateManager)
    : state_manager_(std::move(stateManager)),
      start_time_(std::chrono::steady_clock::now()) {}

DiagnosticsInfo DiagnosticsManager::GetDiagnostics() const {
    DiagnosticsInfo info{};

    // Uptime calculation
    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = now - start_time_;
    info.uptime_seconds = elapsed.count();

    // App state
    if (state_manager_) {
        info.app_state = std::string(AppStateName(state_manager_->GetState()));
    } else {
        info.app_state = "Unknown";
    }

    // Version details from version.h
    info.app_version = version::String();
    info.build_number = version::BUILD_NUMBER;

    // Connected clients (0 placeholder in Phase 2)
    info.connected_clients = 0;

    // Real memory usage from OS
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        info.memory_usage_bytes = pmc.WorkingSetSize;
    } else {
        info.memory_usage_bytes = 0;
    }

    // TODO placeholders:
    info.cpu_usage_percent = 0.0;
    info.packets_sent = 0;
    info.packets_lost = 0;

    return info;
}

} // namespace audiostream::core
