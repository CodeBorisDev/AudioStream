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

void Logger::Log(core::LogLevel level, std::string_view message) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Rotate file if date has rolled over
    RotateLogIfNeeded();

    std::string timestamp = utils::GetCurrentTimeString();
    std::string date_str = utils::GetCurrentDateString();
    std::string level_str = LevelToString(level);

    // Format: [2026-07-15 21:40:21.123] [INFO] Message
    std::string log_entry = "[" + date_str + " " + timestamp + "] [" + level_str + "] " + std::string(message) + "\n";

    // Console output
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
