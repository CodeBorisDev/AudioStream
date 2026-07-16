#pragma once

#include <string>

namespace audiostream::core {

enum class LogLevel {
    DEBUG_LEVEL, // avoid conflicts with macros
    INFO_LEVEL,
    WARNING_LEVEL,
    ERROR_LEVEL
};

struct AudioConfig {
    std::string preferred_device = "default";
    int         buffer_size_ms   = 20;
    bool        auto_start_capture = false;
};

struct ServerConfig {
    std::string server_name;
    int         port         = 8080;
    bool        auto_start   = false;           // auto-start the streaming server when the app opens
    bool        startup_with_windows = false;   // launch the app itself on Windows boot (registry)
    std::string theme;
    std::string log_level;
    AudioConfig audio;
};

// Simple Result pattern wrapper for error propagation
struct Error {
    std::string message;
    int code;
};

template <typename T>
class Result {
public:
    Result(T val) : value_(std::move(val)), has_value_(true) {}
    Result(Error err) : error_(std::move(err)), has_value_(false) {}

    bool HasValue() const { return has_value_; }
    const T& Value() const { return value_; }
    const Error& Err() const { return error_; }

private:
    T value_{};
    Error error_{};
    bool has_value_;
};

} // namespace audiostream::core
