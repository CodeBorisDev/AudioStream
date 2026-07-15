#pragma once

#include "core/interfaces.h"
#include <memory>
#include <atomic>

namespace audiostream::logger   { class Logger; }
namespace audiostream::config   { class ConfigManager; }
namespace audiostream::platform { class ComInitializer; class RegistryManager; }
namespace audiostream::gui      { class MainWindow; }
namespace audiostream::core     { class CoreEngine; class DiagnosticsManager; class StateManager; }

namespace audiostream::app {

class Application : public core::IInitializable {
public:
    Application(
        std::shared_ptr<logger::Logger>            logger,
        std::shared_ptr<config::ConfigManager>     config,
        std::shared_ptr<platform::ComInitializer>  com_initializer,
        std::shared_ptr<platform::RegistryManager> registry_manager,
        std::shared_ptr<gui::MainWindow>           main_window,
        std::shared_ptr<core::CoreEngine>          core_engine,
        std::shared_ptr<core::DiagnosticsManager>  diagnostics_manager
    );
    ~Application() override;

    // IInitializable interface
    bool Initialize() override;
    void Shutdown() override;

    // Run the main window loop
    int Run();

private:
    std::shared_ptr<logger::Logger>            logger_;
    std::shared_ptr<config::ConfigManager>     config_;
    std::shared_ptr<platform::ComInitializer>  com_initializer_;
    std::shared_ptr<platform::RegistryManager> registry_manager_;
    std::shared_ptr<gui::MainWindow>           main_window_;
    std::shared_ptr<core::CoreEngine>          core_engine_;
    std::shared_ptr<core::DiagnosticsManager>  diagnostics_manager_;

    std::atomic<bool> initialized_ = false;
    std::atomic<bool> running_     = false;
};

} // namespace audiostream::app
