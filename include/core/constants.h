#pragma once

// ─────────────────────────────────────────────────────────────────────────────
//  core/constants.h
//
//  Re-exports everything from core/version.h under the legacy
//  audiostream::core namespace so that existing code continues to compile
//  without any changes.
//
//  ⚠  Do NOT add new version constants here.
//     Add them to core/version.h — this file just aliases them.
// ─────────────────────────────────────────────────────────────────────────────

#include "core/version.h"
#include <string_view>

namespace audiostream::core {

// ── Version aliases (backed by audiostream::version) ─────────────────────────
constexpr std::string_view  APP_NAME      = audiostream::version::APP_NAME;
constexpr int               VERSION_MAJOR = audiostream::version::MAJOR;
constexpr int               VERSION_MINOR = audiostream::version::MINOR;
constexpr int               VERSION_PATCH = audiostream::version::PATCH;
constexpr int               BUILD_NUMBER  = audiostream::version::BUILD_NUMBER;

// ── Default configuration values ─────────────────────────────────────────────
constexpr std::string_view CONFIG_FILE_PATH     = "config/config.json";
constexpr std::string_view DEFAULT_SERVER_NAME  = "My AudioStream Server";
constexpr int              DEFAULT_PORT         = 8080;
constexpr bool             DEFAULT_AUTO_START            = false;   // streaming server auto-starts with app
constexpr bool             DEFAULT_STARTUP_WITH_WINDOWS  = false;   // app registers itself on Windows boot
constexpr bool             DEFAULT_MINIMIZE_TO_TRAY      = true;    // minimize hides window to system tray
constexpr std::string_view DEFAULT_THEME        = "dark";
constexpr std::string_view DEFAULT_LOG_LEVEL    = "INFO";

// ── Default audio configuration values ───────────────────────────────────────
constexpr std::string_view DEFAULT_PREFERRED_DEVICE   = "default";
constexpr int              DEFAULT_BUFFER_SIZE_MS     = 20;
constexpr bool             DEFAULT_AUTO_START_CAPTURE = false;

// ── Default encoder configuration values ─────────────────────────────────────
constexpr int  DEFAULT_ENCODER_BITRATE           = 192000;
constexpr int  DEFAULT_ENCODER_FRAME_DURATION_MS = 20;
constexpr int  DEFAULT_ENCODER_COMPLEXITY        = 10;
constexpr bool DEFAULT_ENCODER_VBR               = true;

// ── Default network configuration values ─────────────────────────────────────
constexpr int              DEFAULT_NETWORK_PORT         = 5000;
constexpr std::string_view DEFAULT_BIND_ADDRESS         = "0.0.0.0";
constexpr int              DEFAULT_MAX_CLIENTS          = 8;
constexpr int              DEFAULT_HEARTBEAT_TIMEOUT_MS = 5000;

// ── Default USB direct streaming configuration values ────────────────────────
constexpr std::string_view DEFAULT_TRANSPORT_MODE       = "usb";
constexpr bool             DEFAULT_USB_ENABLED          = true;
constexpr int              DEFAULT_USB_PORT             = 5000;
constexpr bool             DEFAULT_USB_AUTO_ADB_REVERSE = true;
constexpr std::string_view DEFAULT_USB_ADB_PATH         = "auto";

} // namespace audiostream::core
