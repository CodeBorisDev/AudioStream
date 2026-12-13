#include "logger/logger.h"
#include "config/config_manager.h"
#include "platform/com_initializer.h"
#include "platform/registry_manager.h"
#include "gui/window.h"
#include "app/application.h"
#include "core/version.h"
#include "core/constants.h"
#include "core/state_manager.h"
#include "core/diagnostics_manager.h"
#include "core/core_engine.h"
#include "core/application_context.h"
#include "audio/audio_engine.h"
#include <memory>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif
#endif

#ifdef _WIN32
namespace {
struct TimePeriodGuard {
    explicit TimePeriodGuard(UINT ms) : period_ms(ms) {
        active = (timeBeginPeriod(period_ms) == TIMERR_NOERROR);
    }
    ~TimePeriodGuard() {
        if (active) timeEndPeriod(period_ms);
    }
    UINT period_ms;
    bool active = false;
};
} // namespace
#endif

int main() {
#ifdef _WIN32
    TimePeriodGuard timerGuard(1); // Set Windows OS timer resolution to 1.0ms and restore on exit
#endif
    try {
        // ── 1. Logger ─────────────────────────────────────────────────────────
        auto logger = std::make_shared<audiostream::logger::Logger>();
        logger->Info("------------------------------------------");
        logger->Info("  " + audiostream::version::Full());
        logger->Info("  Build date: " + std::string(audiostream::version::RELEASE_DATE));
        logger->Info("  Build type: " + std::string(audiostream::version::BUILD_TYPE));
        logger->Info("------------------------------------------");

        // ── 2. Platform subsystems ────────────────────────────────────────────
        auto com_initializer  = std::make_shared<audiostream::platform::ComInitializer>(logger);
        auto registry_manager = std::make_shared<audiostream::platform::RegistryManager>(logger);

        // ── 3. Configuration ──────────────────────────────────────────────────
        auto config = std::make_shared<audiostream::config::ConfigManager>(
            logger, audiostream::core::CONFIG_FILE_PATH
        );

        // ── 4. Core Engine subsystems (DI — no globals) ───────────────────────
        auto state_manager       = std::make_shared<audiostream::core::StateManager>();
        auto diagnostics_manager = std::make_shared<audiostream::core::DiagnosticsManager>(state_manager);
        
        // Instantiate modern Windows Audio Engine (WASAPI Loopback)
        auto audio_engine        = std::make_shared<audiostream::audio::AudioEngine>(logger);
        
        auto core_engine         = std::make_shared<audiostream::core::CoreEngine>(
            logger, config, state_manager, diagnostics_manager, audio_engine
        );

        // ── 5. Application Context (shared environment) ───────────────────────
        auto app_context = std::make_shared<audiostream::core::ApplicationContext>(
            logger, config, com_initializer, registry_manager
        );
        app_context->SetCoreEngine(core_engine);

        // ── 6. GUI Window (receives CoreEngine for button wiring) ─────────────
        auto main_window = std::make_shared<audiostream::gui::MainWindow>(
            logger, config, core_engine
        );

        // ── 7. Application lifecycle coordinator ──────────────────────────────
        auto app = std::make_unique<audiostream::app::Application>(
            logger,
            config,
            com_initializer,
            registry_manager,
            main_window,
            core_engine,
            diagnostics_manager
        );

        // ── 8. Run ────────────────────────────────────────────────────────────
        int exit_code = app->Run();
        logger->Info("Application exited cleanly.");
        return exit_code;

    } catch (const std::exception& e) {
        std::cerr << "Unhandled fatal exception in main entry: " << e.what() << "\n";
        return -1;
    } catch (...) {
        std::cerr << "Unknown fatal exception in main entry.\n";
        return -1;
    }
}
