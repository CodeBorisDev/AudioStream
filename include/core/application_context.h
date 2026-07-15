#pragma once

#include <memory>

// Forward declarations of external dependencies
namespace audiostream::logger { class Logger; }
namespace audiostream::config { class ConfigManager; }
namespace audiostream::platform { class ComInitializer; class RegistryManager; }

namespace audiostream::core {

class CoreEngine;

class ApplicationContext {
public:
    ApplicationContext(
        std::shared_ptr<logger::Logger> logger,
        std::shared_ptr<config::ConfigManager> config,
        std::shared_ptr<platform::ComInitializer> com,
        std::shared_ptr<platform::RegistryManager> reg
    );
    ~ApplicationContext() = default;

    std::shared_ptr<logger::Logger>            GetLogger() const;
    std::shared_ptr<config::ConfigManager>     GetConfigManager() const;
    std::shared_ptr<platform::ComInitializer>  GetComInitializer() const;
    std::shared_ptr<platform::RegistryManager> GetRegistryManager() const;

    // Set core engine reference (post-bootstrap linking)
    void SetCoreEngine(std::shared_ptr<CoreEngine> coreEngine);
    std::shared_ptr<CoreEngine> GetCoreEngine() const;

private:
    std::shared_ptr<logger::Logger>            logger_;
    std::shared_ptr<config::ConfigManager>     config_;
    std::shared_ptr<platform::ComInitializer>  com_;
    std::shared_ptr<platform::RegistryManager> reg_;
    std::shared_ptr<CoreEngine>                core_engine_;
};

} // namespace audiostream::core
