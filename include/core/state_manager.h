#pragma once

#include <string_view>
#include <mutex>

namespace audiostream::core {

enum class AppState {
    Stopped,
    Starting,
    Running,
    Stopping,
    Error
};

constexpr std::string_view AppStateName(AppState state) noexcept {
    switch (state) {
        case AppState::Stopped:  return "Stopped";
        case AppState::Starting: return "Starting";
        case AppState::Running:  return "Running";
        case AppState::Stopping: return "Stopping";
        case AppState::Error:    return "Error";
        default:                 return "Unknown";
    }
}

class StateManager {
public:
    StateManager();
    ~StateManager() = default;

    void SetState(AppState newState);
    AppState GetState() const;
    bool IsRunning() const;

private:
    mutable std::mutex mutex_;
    AppState current_state_;
};

} // namespace audiostream::core
