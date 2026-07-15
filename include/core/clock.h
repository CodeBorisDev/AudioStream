#pragma once

#include <chrono>

namespace audiostream::core {

class Clock {
public:
    Clock();
    ~Clock() = default;

    // Resets the clock start time and resets delta calculation
    void Reset();

    // Ticks the clock, calculating delta time since the last tick
    void Tick();

    // Returns time elapsed since creation or Reset() (in seconds)
    double GetElapsedTime() const;

    // Returns delta time calculated at the last Tick() call (in seconds)
    double GetDeltaTime() const;

    // Returns current system time point in steady clock
    std::chrono::steady_clock::time_point GetCurrentTimePoint() const;

private:
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point last_tick_time_;
    double delta_time_;
};

} // namespace audiostream::core
