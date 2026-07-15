#pragma once

#include <chrono>

namespace audiostream::core {

class PerformanceTimer {
public:
    PerformanceTimer();
    ~PerformanceTimer() = default;

    void Start();
    void Stop();
    void Reset();

    // Returns elapsed milliseconds. If running, returns elapsed time up to now.
    double GetElapsedMilliseconds() const;

private:
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point stop_time_;
    bool is_running_;
};

} // namespace audiostream::core
