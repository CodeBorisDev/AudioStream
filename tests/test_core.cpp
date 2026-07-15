// test_core.cpp  — Phase 2 unit tests for core engine subsystems

#include "core/state_manager.h"
#include "core/performance_timer.h"
#include "core/clock.h"
#include "core/diagnostics_manager.h"
#include "core/core_engine.h"
#include <cassert>
#include <iostream>
#include <thread>
#include <chrono>

namespace tests {

// ── StateManager ─────────────────────────────────────────────────────────────
void TestStateManagerInitialState() {
    audiostream::core::StateManager sm;
    assert(sm.GetState() == audiostream::core::AppState::Stopped);
    assert(!sm.IsRunning());
    std::cout << "[PASS] StateManager: Initial state is Stopped\n";
}

void TestStateManagerTransitions() {
    audiostream::core::StateManager sm;

    sm.SetState(audiostream::core::AppState::Starting);
    assert(sm.GetState() == audiostream::core::AppState::Starting);

    sm.SetState(audiostream::core::AppState::Running);
    assert(sm.GetState() == audiostream::core::AppState::Running);
    assert(sm.IsRunning());

    sm.SetState(audiostream::core::AppState::Stopping);
    assert(!sm.IsRunning());

    sm.SetState(audiostream::core::AppState::Stopped);
    assert(sm.GetState() == audiostream::core::AppState::Stopped);

    sm.SetState(audiostream::core::AppState::Error);
    assert(sm.GetState() == audiostream::core::AppState::Error);

    std::cout << "[PASS] StateManager: All state transitions correct\n";
}

// ── PerformanceTimer ─────────────────────────────────────────────────────────
void TestPerformanceTimerMeasuresElapsed() {
    audiostream::core::PerformanceTimer timer;
    timer.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    timer.Stop();
    double elapsed = timer.GetElapsedMilliseconds();
    assert(elapsed >= 5.0);   // at least 5ms (generous lower bound for CI)
    assert(elapsed < 5000.0); // sanity upper bound
    std::cout << "[PASS] PerformanceTimer: Measured " << elapsed << " ms\n";
}

void TestPerformanceTimerReset() {
    audiostream::core::PerformanceTimer timer;
    timer.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    timer.Stop();
    timer.Reset();
    double elapsed = timer.GetElapsedMilliseconds();
    assert(elapsed < 1.0);  // effectively zero after reset
    std::cout << "[PASS] PerformanceTimer: Reset works correctly\n";
}

// ── Clock ─────────────────────────────────────────────────────────────────────
void TestClockElapsedTime() {
    audiostream::core::Clock clock;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    double elapsed = clock.GetElapsedTime();
    assert(elapsed >= 0.01); // at least 10ms
    std::cout << "[PASS] Clock: Elapsed time = " << elapsed * 1000.0 << " ms\n";
}

void TestClockDeltaTime() {
    audiostream::core::Clock clock;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    clock.Tick();
    double delta = clock.GetDeltaTime();
    assert(delta > 0.0);
    std::cout << "[PASS] Clock: Delta time = " << delta * 1000.0 << " ms\n";
}

// ── DiagnosticsManager ───────────────────────────────────────────────────────
void TestDiagnosticsManager() {
    auto sm = std::make_shared<audiostream::core::StateManager>();
    sm->SetState(audiostream::core::AppState::Running);

    audiostream::core::DiagnosticsManager dm(sm);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));

    auto info = dm.GetDiagnostics();
    assert(info.uptime_seconds >= 0.0);
    assert(info.app_state == "Running");
    assert(info.connected_clients == 0);
    assert(!info.app_version.empty());
    assert(info.build_number > 0);
    std::cout << "[PASS] DiagnosticsManager: uptime=" << info.uptime_seconds
              << "s state=" << info.app_state
              << " version=" << info.app_version << "\n";
}

// ── CoreEngine lifecycle ──────────────────────────────────────────────────────
void TestCoreEngineLifecycle() {
    auto sm   = std::make_shared<audiostream::core::StateManager>();
    auto dm   = std::make_shared<audiostream::core::DiagnosticsManager>(sm);
    audiostream::core::CoreEngine engine(nullptr, nullptr, sm, dm);

    assert(engine.Initialize());
    assert(sm->GetState() == audiostream::core::AppState::Stopped);

    assert(engine.Start());
    assert(sm->GetState() == audiostream::core::AppState::Running);
    assert(sm->IsRunning());

    engine.Stop();
    assert(sm->GetState() == audiostream::core::AppState::Stopped);
    assert(!sm->IsRunning());

    engine.Shutdown();
    std::cout << "[PASS] CoreEngine: Initialize -> Start -> Stop -> Shutdown lifecycle correct\n";
}

} // namespace tests

// Registered from test_main.cpp
void RunCoreTests() {
    std::cout << "\n== Core Engine Tests ==\n";
    tests::TestStateManagerInitialState();
    tests::TestStateManagerTransitions();
    tests::TestPerformanceTimerMeasuresElapsed();
    tests::TestPerformanceTimerReset();
    tests::TestClockElapsedTime();
    tests::TestClockDeltaTime();
    tests::TestDiagnosticsManager();
    tests::TestCoreEngineLifecycle();
    std::cout << "== All Core Tests Passed ==\n\n";
}
