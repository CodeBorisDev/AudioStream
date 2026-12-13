#include "logger/logger.h"
#include "utils/helpers.h"
#include <iostream>
#include <filesystem>

namespace audiostream::logger {

Logger::Logger() {
    // Ensure logs directory exists
    utils::CreateDirectoryRecursive(log_dir_);
    RotateLogIfNeeded();
    Info("Logger initialized successfully.");
}

Logger::~Logger() {
    Info("Logger shutting down.");
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

void Logger::SetMinLevel(core::LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    min_level_ = level;
}

void Logger::SetMinLevelFromString(std::string_view level) {
    if (level == "DEBUG" || level == "debug") {
        SetMinLevel(core::LogLevel::DEBUG_LEVEL);
    } else if (level == "WARNING" || level == "WARN" || level == "warning" || level == "warn") {
        SetMinLevel(core::LogLevel::WARNING_LEVEL);
    } else if (level == "ERROR" || level == "error") {
        SetMinLevel(core::LogLevel::ERROR_LEVEL);
    } else {
        SetMinLevel(core::LogLevel::INFO_LEVEL);
    }
}

core::LogLevel Logger::GetMinLevel() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return min_level_;
}

void Logger::SetUiNotifyCallback(std::function<void()> callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    ui_notify_cb_ = std::move(callback);
}

void Logger::DrainUiLogs(std::vector<std::string>& outLogs) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_ui_logs_.empty()) return;
    outLogs.insert(outLogs.end(),
                   std::make_move_iterator(pending_ui_logs_.begin()),
                   std::make_move_iterator(pending_ui_logs_.end()));
    pending_ui_logs_.clear();
}

void Logger::Log(core::LogLevel level, std::string_view message) {
    std::function<void()> notifyCb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (static_cast<int>(level) < static_cast<int>(min_level_)) {
            return;
        }
        
        // Rotate file if date has rolled over
        RotateLogIfNeeded();

        std::string timestamp = utils::GetCurrentTimeString();
        std::string date_str  = utils::GetCurrentDateString();
        std::string level_str = LevelToString(level);

        // Format for file/stdout: [2026-07-15 21:40:21.123] [INFO] Message
        std::string log_entry = "[" + date_str + " " + timestamp + "] [" + level_str + "] " + std::string(message) + "\n";

        // Console output (when attached to a debugger/CLI)
        if (level == core::LogLevel::ERROR_LEVEL) {
            std::cerr << log_entry;
        } else {
            std::cout << log_entry;
        }

        // File output
        if (log_file_.is_open()) {
            log_file_ << log_entry;
            log_file_.flush();
        }

        // Buffer compact line for GUI Diagnostics Console
        std::string ui_entry = "[" + timestamp + "] [" + level_str + "] " + std::string(message);
        if (pending_ui_logs_.size() >= 500) {
            pending_ui_logs_.erase(pending_ui_logs_.begin());
        }
        bool shouldNotify = pending_ui_logs_.empty();
        pending_ui_logs_.push_back(std::move(ui_entry));
        if (shouldNotify && ui_notify_cb_) {
            notifyCb = ui_notify_cb_;
        }
    }

    if (notifyCb) {
        notifyCb();
    }
}

void Logger::Debug(std::string_view message) { Log(core::LogLevel::DEBUG_LEVEL, message); }
void Logger::Info(std::string_view message) { Log(core::LogLevel::INFO_LEVEL, message); }
void Logger::Warn(std::string_view message) { Log(core::LogLevel::WARNING_LEVEL, message); }
void Logger::Error(std::string_view message) { Log(core::LogLevel::ERROR_LEVEL, message); }

void Logger::RotateLogIfNeeded() {
    std::string today = utils::GetCurrentDateString();
    if (today != current_log_date_) {
        if (log_file_.is_open()) {
            log_file_.close();
        }

        current_log_date_ = today;
        std::string filename = log_dir_ + "/" + today + ".log";
        
        log_file_.open(filename, std::ios::out | std::ios::app);
        if (!log_file_.is_open()) {
            std::cerr << "Failed to open log file: " << filename << "\n";
        }
    }
}

std::string Logger::LevelToString(core::LogLevel level) const {
    switch (level) {
        case core::LogLevel::DEBUG_LEVEL:   return "DEBUG";
        case core::LogLevel::INFO_LEVEL:    return "INFO";
        case core::LogLevel::WARNING_LEVEL: return "WARN";
        case core::LogLevel::ERROR_LEVEL:   return "ERROR";
    }
    return "UNKNOWN";
}

} // namespace audiostream::logger
