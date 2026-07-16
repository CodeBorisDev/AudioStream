#include "app/application.h"
#include "logger/logger.h"
#include "config/config_manager.h"
#include "platform/com_initializer.h"
#include "platform/registry_manager.h"
#include "gui/window.h"
#include "core/core_engine.h"
#include "core/diagnostics_manager.h"
#include "core/state_manager.h"
#include "utils/helpers.h"
#include "core/version.h"
#include "core/constants.h"
#include <thread>
#include <chrono>

namespace audiostream::app {

Application::Application(
    std::shared_ptr<logger::Logger>            logger,
    std::shared_ptr<config::ConfigManager>     config,
    std::shared_ptr<platform::ComInitializer>  com_initializer,
    std::shared_ptr<platform::RegistryManager> registry_manager,
    std::shared_ptr<gui::MainWindow>           main_window,
    std::shared_ptr<core::CoreEngine>          core_engine,
    std::shared_ptr<core::DiagnosticsManager>  diagnostics_manager
) : logger_(std::move(logger)),
    config_(std::move(config)),
    com_initializer_(std::move(com_initializer)),
    registry_manager_(std::move(registry_manager)),
    main_window_(std::move(main_window)),
    core_engine_(std::move(core_engine)),
    diagnostics_manager_(std::move(diagnostics_manager)) {}

Application::~Application() {
    if (initialized_) {
        Shutdown();
    }
}

bool Application::Initialize() {
    if (initialized_) return true;

    if (logger_) {
        logger_->Info("Starting Application initialization sequence...");
        logger_->Info("Version: " + audiostream::version::Full());
    }

    // 1. Check COM runtime setup
    if (com_initializer_ && !com_initializer_->IsInitialized()) {
        if (logger_) logger_->Error("Cannot boot application without COM runtime initialization.");
        return false;
    }

    // 2. Load system configurations
    if (config_) {
        if (!config_->Load()) {
            if (logger_) logger_->Warn("Configuration could not be fully loaded. Using defaults.");
        }
    }

    // 3. Sync Windows registry auto-launch with startup_with_windows config
    if (config_ && registry_manager_) {
        bool config_startup = config_->GetConfig().startup_with_windows;
        bool reg_startup    = registry_manager_->IsAutoStartEnabled();
        if (config_startup != reg_startup) {
            if (logger_) {
                logger_->Info("Syncing registry startup-with-windows: "
                    + std::string(config_startup ? "ON" : "OFF"));
            }
            registry_manager_->SetAutoStart(config_startup);
        }
    }

    // 4. Initialize CoreEngine
    if (core_engine_) {
        if (!core_engine_->Initialize()) {
            if (logger_) logger_->Error("Failed to initialize CoreEngine.");
            return false;
        }
        if (logger_) logger_->Info("Core Engine initialized.");
    }

    // 5. Create Main GUI Window
    if (main_window_) {
        std::wstring wtitle = utils::ToWideString(
            std::string(audiostream::version::APP_NAME)
        );
        if (!main_window_->Create(wtitle, 1120, 540)) {
            if (logger_) logger_->Error("Failed to initialize Main GUI Window.");
            return false;
        }
    }

    initialized_ = true;
    if (logger_) logger_->Info("Application framework initialized successfully.");
    return true;
}

int Application::Run() {
    if (!initialized_) {
        if (!Initialize()) return -1;
    }

    if (logger_) logger_->Info("Running Application main loop...");
    running_ = true;

    // Auto-start the streaming server if configured to do so
    if (core_engine_) {
        if (config_ && config_->GetConfig().auto_start) {
            if (logger_) logger_->Info("auto_start is enabled — starting streaming server automatically.");
            core_engine_->Start();
        } else {
            if (logger_) logger_->Info("auto_start is disabled — server ready, waiting for manual Start.");
        }
    }

    // Show GUI
    if (main_window_) {
        main_window_->Show(SW_SHOWNORMAL);
        main_window_->AppendLog("[INFO]  Application running. Ready to receive commands.");
        if (diagnostics_manager_) {
            auto info = diagnostics_manager_->GetDiagnostics();
            main_window_->AppendLog("[INFO]  State: " + info.app_state);
            main_window_->AppendLog("[INFO]  Version: " + info.app_version
                + " (build " + std::to_string(info.build_number) + ")");
        }
    }

    // Standard message + update loop
    while (running_) {
        if (main_window_) {
            if (!main_window_->ProcessMessages()) {
                running_ = false;
            }
        } else {
            running_ = false;
        }

        // Tick the core engine every loop iteration
        if (core_engine_) core_engine_->Update();

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    Shutdown();
    return 0;
}

void Application::Shutdown() {
    if (!initialized_) return;

    if (logger_) logger_->Info("Starting Application shutdown sequence...");

    if (core_engine_) core_engine_->Shutdown();

    if (config_) config_->Save();

    running_     = false;
    initialized_ = false;

    if (logger_) logger_->Info("Application shutdown completed successfully.");
}

} // namespace audiostream::app
