#include "core/clock.h"

namespace audiostream::core {

Clock::Clock()
    : start_time_(std::chrono::steady_clock::now()),
      last_tick_time_(start_time_),
      delta_time_(0.0) {}

void Clock::Reset() {
    start_time_ = std::chrono::steady_clock::now();
    last_tick_time_ = start_time_;
    delta_time_ = 0.0;
}

void Clock::Tick() {
    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> delta = now - last_tick_time_;
    delta_time_ = delta.count();
    last_tick_time_ = now;
}

double Clock::GetElapsedTime() const {
    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = now - start_time_;
    return elapsed.count();
}

double Clock::GetDeltaTime() const {
    return delta_time_;
}

std::chrono::steady_clock::time_point Clock::GetCurrentTimePoint() const {
    return std::chrono::steady_clock::now();
}

} // namespace audiostream::core
