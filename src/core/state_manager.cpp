#include "core/state_manager.h"

namespace audiostream::core {

StateManager::StateManager() : current_state_(AppState::Stopped) {}

void StateManager::SetState(AppState newState) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_state_ = newState;
}

AppState StateManager::GetState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_;
}

bool StateManager::IsRunning() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_state_ == AppState::Running;
}

} // namespace audiostream::core
