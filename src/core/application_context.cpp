#include "core/application_context.h"
#include "logger/logger.h"
#include "config/config_manager.h"
#include "platform/com_initializer.h"
#include "platform/registry_manager.h"

namespace audiostream::core {

ApplicationContext::ApplicationContext(
    std::shared_ptr<logger::Logger>            logger,
    std::shared_ptr<config::ConfigManager>     config,
    std::shared_ptr<platform::ComInitializer>  com,
    std::shared_ptr<platform::RegistryManager> reg
)
    : logger_(std::move(logger)),
      config_(std::move(config)),
      com_(std::move(com)),
      reg_(std::move(reg)) {}

std::shared_ptr<logger::Logger> ApplicationContext::GetLogger() const {
    return logger_;
}

std::shared_ptr<config::ConfigManager> ApplicationContext::GetConfigManager() const {
    return config_;
}

std::shared_ptr<platform::ComInitializer> ApplicationContext::GetComInitializer() const {
    return com_;
}

std::shared_ptr<platform::RegistryManager> ApplicationContext::GetRegistryManager() const {
    return reg_;
}

void ApplicationContext::SetCoreEngine(std::shared_ptr<CoreEngine> coreEngine) {
    core_engine_ = std::move(coreEngine);
}

std::shared_ptr<CoreEngine> ApplicationContext::GetCoreEngine() const {
    return core_engine_;
}

} // namespace audiostream::core
