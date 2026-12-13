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

struct EncoderConfig {
    int  bitrate           = 192000;
    int  frame_duration_ms = 20;
    int  complexity        = 10;
    bool vbr               = true;
};

struct NetworkConfig {
    int         port                 = 5000;
    std::string bind_address         = "0.0.0.0";
    int         max_clients          = 8;
    int         heartbeat_timeout_ms = 5000;
};

struct UsbConfig {
    std::string transport_mode   = "usb";  // "usb" (USB Direct only, no network), "udp" (LAN), "both"
    bool        enabled          = true;   // enable direct USB (TCP-over-ADB) streaming
    int         port             = 5000;   // TCP port tunneled over USB via adb reverse
    bool        auto_adb_reverse = true;   // automatically run `adb reverse` when USB phone connects
    std::string adb_path         = "auto"; // "auto" or explicit path to adb.exe
};

struct ServerConfig {
    std::string   server_name;
    int           port                 = 8080;
    bool          auto_start           = false; // auto-start streaming server when app opens
    bool          startup_with_windows = false; // launch app on Windows boot
    bool          minimize_to_tray     = true;  // hide window to system tray when minimized
    bool          audio_debug          = false; // enable detailed audio & pipeline developer statistics
    std::string   theme;
    std::string   log_level;
    AudioConfig   audio;
    EncoderConfig encoder;
    NetworkConfig network;
    UsbConfig     usb;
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
