#pragma once

#include "core/types.h"
#include <string>
#include <string_view>
#include <memory>

namespace audiostream::logger { class Logger; }

namespace audiostream::config {

class ConfigManager {
public:
    ConfigManager(std::shared_ptr<logger::Logger> logger, std::string_view config_path);
    ~ConfigManager() = default;

    // Load configuration. If missing, it will generate the defaults first.
    bool Load();
    bool Save();

    // Getters and setters
    const core::ServerConfig& GetConfig() const { return config_; }
    core::ServerConfig& GetMutableConfig() { return config_; }
    void SetServerName(std::string_view name);
#ifdef SetPort
#undef SetPort
#endif
    void SetPort(int port);
    void SetAutoStart(bool autostart);
    void SetStartupWithWindows(bool enable);
    void SetTheme(std::string_view theme);
    void SetLogLevel(std::string_view level);

private:
    void SetToDefaults();

    std::shared_ptr<logger::Logger> logger_;
    std::string config_path_;
    core::ServerConfig config_;
};

} // namespace audiostream::config
