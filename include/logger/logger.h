#pragma once

#include "core/types.h"
#include <string>
#include <string_view>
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
    
    // Explicit helpers for simple logs
    void Debug(std::string_view message);
    void Info(std::string_view message);
    void Warn(std::string_view message);
    void Error(std::string_view message);

private:
    void RotateLogIfNeeded();
    std::string LevelToString(core::LogLevel level) const;

    std::mutex mutex_;
    std::ofstream log_file_;
    std::string current_log_date_;
    std::string log_dir_ = "logs";
};

} // namespace audiostream::logger
