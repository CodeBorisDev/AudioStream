#include "core/diagnostics_manager.h"
#include "core/state_manager.h"
#include "core/version.h"
#include "core/interfaces/iaudio_engine.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

namespace audiostream::core {

static uint64_t FileTimeToUInt64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

DiagnosticsManager::DiagnosticsManager(std::shared_ptr<StateManager> stateManager)
    : state_manager_(std::move(stateManager)),
      start_time_(std::chrono::steady_clock::now()) {
    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    num_processors_ = (sysInfo.dwNumberOfProcessors > 0) ? static_cast<int>(sysInfo.dwNumberOfProcessors) : 1;

    FILETIME ftSys, ftCreation, ftExit, ftKernel, ftUser;
    GetSystemTimeAsFileTime(&ftSys);
    if (GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser)) {
        last_cpu_sys_time_  = FileTimeToUInt64(ftSys);
        last_cpu_proc_time_ = FileTimeToUInt64(ftKernel) + FileTimeToUInt64(ftUser);
    }
}

void DiagnosticsManager::SetAudioEngine(std::shared_ptr<IAudioEngine> audioEngine) {
    audio_engine_ = std::move(audioEngine);
}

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

    // Live network / audio telemetry
    info.connected_clients = 0;
    info.packets_sent      = 0;
    info.packets_lost      = 0;
    if (auto ae = audio_engine_.lock()) {
        if (auto netStats = ae->GetNetworkStatistics()) {
            info.connected_clients = static_cast<int>(netStats->GetConnectedClients());
            info.packets_sent      = netStats->GetPacketsSent();
            info.packets_lost      = netStats->GetDroppedPackets();
        }
    }

    // Real memory usage from OS
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        info.memory_usage_bytes = pmc.WorkingSetSize;
    } else {
        info.memory_usage_bytes = 0;
    }

    // Real process CPU usage percentage
    {
        std::lock_guard<std::mutex> lock(cpu_mutex_);
        FILETIME ftSys, ftCreation, ftExit, ftKernel, ftUser;
        GetSystemTimeAsFileTime(&ftSys);
        if (GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser)) {
            uint64_t sysNow  = FileTimeToUInt64(ftSys);
            uint64_t procNow = FileTimeToUInt64(ftKernel) + FileTimeToUInt64(ftUser);
            uint64_t sysDelta = (sysNow > last_cpu_sys_time_) ? (sysNow - last_cpu_sys_time_) : 0;
            if (sysDelta >= 2000000ULL) { // Sample at >= 200ms intervals for stable readings
                uint64_t procDelta = (procNow >= last_cpu_proc_time_) ? (procNow - last_cpu_proc_time_) : 0;
                double pct = (static_cast<double>(procDelta) / static_cast<double>(sysDelta)) * 100.0 / num_processors_;
                last_cpu_percent_   = (pct > 100.0) ? 100.0 : pct;
                last_cpu_sys_time_  = sysNow;
                last_cpu_proc_time_ = procNow;
            }
        }
        info.cpu_usage_percent = last_cpu_percent_;
    }

    return info;
}

} // namespace audiostream::core
