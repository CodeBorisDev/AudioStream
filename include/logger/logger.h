#pragma once

#include "core/types.h"
#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <mutex>
#include <fstream>
#include <memory>

namespace audiostream::logger {

class Logger {
public:
    Logger();
    ~Logger();

    // Prevent copying
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void Log(core::LogLevel level, std::string_view message);

    // Runtime log level filter
    void SetMinLevel(core::LogLevel level);
    void SetMinLevelFromString(std::string_view level);
    core::LogLevel GetMinLevel() const;

    // UI Diagnostics Console sink (thread-safe buffered log queue + wake callback)
    void SetUiNotifyCallback(std::function<void()> callback);
    void DrainUiLogs(std::vector<std::string>& outLogs);
    
    // Explicit helpers for simple logs
    void Debug(std::string_view message);
    void Info(std::string_view message);
    void Warn(std::string_view message);
    void Error(std::string_view message);

private:
    void RotateLogIfNeeded();
    std::string LevelToString(core::LogLevel level) const;

    mutable std::mutex mutex_;
    std::ofstream log_file_;
    std::string current_log_date_;
    std::string log_dir_ = "logs";
    core::LogLevel min_level_ = core::LogLevel::INFO_LEVEL;

    std::vector<std::string> pending_ui_logs_;
    std::function<void()>    ui_notify_cb_;
};

} // namespace audiostream::logger
