#include "core/performance_timer.h"

namespace audiostream::core {

PerformanceTimer::PerformanceTimer()
    : start_time_(std::chrono::steady_clock::now()),
      stop_time_(start_time_),
      is_running_(false) {}

void PerformanceTimer::Start() {
    start_time_ = std::chrono::steady_clock::now();
    is_running_ = true;
}

void PerformanceTimer::Stop() {
    if (is_running_) {
        stop_time_ = std::chrono::steady_clock::now();
        is_running_ = false;
    }
}

void PerformanceTimer::Reset() {
    start_time_ = std::chrono::steady_clock::now();
    stop_time_ = start_time_;
    is_running_ = false;
}

double PerformanceTimer::GetElapsedMilliseconds() const {
    if (is_running_) {
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<double, std::milli> elapsed = now - start_time_;
        return elapsed.count();
    } else {
        std::chrono::duration<double, std::milli> elapsed = stop_time_ - start_time_;
        return elapsed.count();
    }
}

} // namespace audiostream::core
