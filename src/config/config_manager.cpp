#include "config/config_manager.h"
#include "logger/logger.h"
#include "utils/helpers.h"
#include "core/constants.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>

namespace audiostream::config {

using json = nlohmann::json;

ConfigManager::ConfigManager(std::shared_ptr<logger::Logger> logger, std::string_view config_path)
    : logger_(std::move(logger)), config_path_(config_path) {
    SetToDefaults();
}

bool ConfigManager::Load() {
    if (!utils::FileExists(config_path_)) {
        if (logger_) {
            logger_->Info("Config file not found. Creating default configuration.");
        }
        SetToDefaults();
        return Save();
    }

    try {
        std::ifstream f(config_path_);
        if (!f.is_open()) {
            if (logger_) {
                logger_->Error("Could not open config file for reading: " + config_path_);
            }
            return false;
        }

        json data = json::parse(f);
        
        config_.server_name          = data.value("server_name",          std::string(core::DEFAULT_SERVER_NAME));
        config_.port                 = data.value("port",                 core::DEFAULT_PORT);
        config_.auto_start           = data.value("auto_start",           core::DEFAULT_AUTO_START);
        config_.startup_with_windows = data.value("startup_with_windows", core::DEFAULT_STARTUP_WITH_WINDOWS);
        config_.minimize_to_tray     = data.value("minimize_to_tray",     core::DEFAULT_MINIMIZE_TO_TRAY);
        config_.audio_debug          = data.value("audio_debug",          false);
        config_.theme                = data.value("theme",                std::string(core::DEFAULT_THEME));
        config_.log_level            = data.value("log_level",            std::string(core::DEFAULT_LOG_LEVEL));

        if (data.contains("audio")) {
            auto audioData = data["audio"];
            config_.audio.preferred_device   = audioData.value("preferred_device",   std::string(core::DEFAULT_PREFERRED_DEVICE));
            config_.audio.buffer_size_ms     = audioData.value("buffer_size_ms",     core::DEFAULT_BUFFER_SIZE_MS);
            config_.audio.auto_start_capture = audioData.value("auto_start_capture", core::DEFAULT_AUTO_START_CAPTURE);
        } else {
            config_.audio.preferred_device   = core::DEFAULT_PREFERRED_DEVICE;
            config_.audio.buffer_size_ms     = core::DEFAULT_BUFFER_SIZE_MS;
            config_.audio.auto_start_capture = core::DEFAULT_AUTO_START_CAPTURE;
        }

        if (data.contains("encoder")) {
            auto encData = data["encoder"];
            config_.encoder.bitrate           = encData.value("bitrate",           core::DEFAULT_ENCODER_BITRATE);
            config_.encoder.frame_duration_ms = encData.value("frame_duration_ms", core::DEFAULT_ENCODER_FRAME_DURATION_MS);
            config_.encoder.complexity        = encData.value("complexity",        core::DEFAULT_ENCODER_COMPLEXITY);
            config_.encoder.vbr               = encData.value("vbr",               core::DEFAULT_ENCODER_VBR);
        } else {
            config_.encoder.bitrate           = core::DEFAULT_ENCODER_BITRATE;
            config_.encoder.frame_duration_ms = core::DEFAULT_ENCODER_FRAME_DURATION_MS;
            config_.encoder.complexity        = core::DEFAULT_ENCODER_COMPLEXITY;
            config_.encoder.vbr               = core::DEFAULT_ENCODER_VBR;
        }

        if (data.contains("network")) {
            auto netData = data["network"];
            config_.network.port                 = netData.value("port",                 core::DEFAULT_NETWORK_PORT);
            config_.network.bind_address         = netData.value("bind_address",         std::string(core::DEFAULT_BIND_ADDRESS));
            config_.network.max_clients          = netData.value("max_clients",          core::DEFAULT_MAX_CLIENTS);
            config_.network.heartbeat_timeout_ms = netData.value("heartbeat_timeout_ms", core::DEFAULT_HEARTBEAT_TIMEOUT_MS);
        } else {
            config_.network.port                 = core::DEFAULT_NETWORK_PORT;
            config_.network.bind_address         = core::DEFAULT_BIND_ADDRESS;
            config_.network.max_clients          = core::DEFAULT_MAX_CLIENTS;
            config_.network.heartbeat_timeout_ms = core::DEFAULT_HEARTBEAT_TIMEOUT_MS;
        }

        if (data.contains("usb")) {
            auto usbData = data["usb"];
            config_.usb.transport_mode   = usbData.value("transport_mode",   std::string(core::DEFAULT_TRANSPORT_MODE));
            config_.usb.enabled          = usbData.value("enabled",          core::DEFAULT_USB_ENABLED);
            config_.usb.port             = usbData.value("port",             core::DEFAULT_USB_PORT);
            config_.usb.auto_adb_reverse = usbData.value("auto_adb_reverse", core::DEFAULT_USB_AUTO_ADB_REVERSE);
            config_.usb.adb_path         = usbData.value("adb_path",         std::string(core::DEFAULT_USB_ADB_PATH));
        } else {
            config_.usb.transport_mode   = core::DEFAULT_TRANSPORT_MODE;
            config_.usb.enabled          = core::DEFAULT_USB_ENABLED;
            config_.usb.port             = core::DEFAULT_USB_PORT;
            config_.usb.auto_adb_reverse = core::DEFAULT_USB_AUTO_ADB_REVERSE;
            config_.usb.adb_path         = core::DEFAULT_USB_ADB_PATH;
        }
        
        if (logger_) {
            logger_->SetMinLevelFromString(config_.log_level);
            logger_->Info("Configuration loaded successfully from: " + config_path_);
        }
        return true;
    } catch (const std::exception& e) {
        if (logger_) {
            logger_->Error(std::string("Error parsing config JSON: ") + e.what());
        }
        // Fallback to default in case of corruption
        SetToDefaults();
        return false;
    }
}

bool ConfigManager::Save() {
    try {
        // Ensure parent directory exists
        std::filesystem::path p(config_path_);
        if (p.has_parent_path()) {
            utils::CreateDirectoryRecursive(p.parent_path().string());
        }

        std::ofstream f(config_path_);
        if (!f.is_open()) {
            if (logger_) {
                logger_->Error("Could not open config file for writing: " + config_path_);
            }
            return false;
        }

        json data;
        data["server_name"]          = config_.server_name;
        data["port"]                 = config_.port;
        data["auto_start"]           = config_.auto_start;
        data["startup_with_windows"] = config_.startup_with_windows;
        data["minimize_to_tray"]     = config_.minimize_to_tray;
        data["audio_debug"]          = config_.audio_debug;
        data["theme"]                = config_.theme;
        data["log_level"]            = config_.log_level;

        json audioData;
        audioData["preferred_device"]   = config_.audio.preferred_device;
        audioData["buffer_size_ms"]     = config_.audio.buffer_size_ms;
        audioData["auto_start_capture"] = config_.audio.auto_start_capture;
        data["audio"] = audioData;

        json encoderData;
        encoderData["bitrate"]           = config_.encoder.bitrate;
        encoderData["frame_duration_ms"] = config_.encoder.frame_duration_ms;
        encoderData["complexity"]        = config_.encoder.complexity;
        encoderData["vbr"]               = config_.encoder.vbr;
        data["encoder"] = encoderData;

        json netData;
        netData["port"]                 = config_.network.port;
        netData["bind_address"]         = config_.network.bind_address;
        netData["max_clients"]          = config_.network.max_clients;
        netData["heartbeat_timeout_ms"] = config_.network.heartbeat_timeout_ms;
        data["network"] = netData;

        json usbData;
        usbData["transport_mode"]   = config_.usb.transport_mode;
        usbData["enabled"]          = config_.usb.enabled;
        usbData["port"]             = config_.usb.port;
        usbData["auto_adb_reverse"] = config_.usb.auto_adb_reverse;
        usbData["adb_path"]         = config_.usb.adb_path;
        data["usb"] = usbData;

        f << data.dump(4);
        if (logger_) {
            logger_->Info("Configuration saved successfully to: " + config_path_);
        }
        return true;
    } catch (const std::exception& e) {
        if (logger_) {
            logger_->Error(std::string("Error writing config JSON: ") + e.what());
        }
        return false;
    }
}

void ConfigManager::SetServerName(std::string_view name) {
    config_.server_name = name;
}

void ConfigManager::SetPort(int port) {
    config_.port = port;
}

void ConfigManager::SetAutoStart(bool autostart) {
    config_.auto_start = autostart;
}

void ConfigManager::SetStartupWithWindows(bool enable) {
    config_.startup_with_windows = enable;
}

void ConfigManager::SetTheme(std::string_view theme) {
    config_.theme = theme;
}

void ConfigManager::SetLogLevel(std::string_view level) {
    config_.log_level = level;
}

void ConfigManager::SetToDefaults() {
    config_.server_name          = core::DEFAULT_SERVER_NAME;
    config_.port                 = core::DEFAULT_PORT;
    config_.auto_start           = core::DEFAULT_AUTO_START;
    config_.startup_with_windows = core::DEFAULT_STARTUP_WITH_WINDOWS;
    config_.minimize_to_tray     = core::DEFAULT_MINIMIZE_TO_TRAY;
    config_.audio_debug          = false;
    config_.theme                = core::DEFAULT_THEME;
    config_.log_level            = core::DEFAULT_LOG_LEVEL;

    config_.audio.preferred_device   = core::DEFAULT_PREFERRED_DEVICE;
    config_.audio.buffer_size_ms     = core::DEFAULT_BUFFER_SIZE_MS;
    config_.audio.auto_start_capture = core::DEFAULT_AUTO_START_CAPTURE;

    config_.encoder.bitrate           = core::DEFAULT_ENCODER_BITRATE;
    config_.encoder.frame_duration_ms = core::DEFAULT_ENCODER_FRAME_DURATION_MS;
    config_.encoder.complexity        = core::DEFAULT_ENCODER_COMPLEXITY;
    config_.encoder.vbr               = core::DEFAULT_ENCODER_VBR;

    config_.network.port                 = core::DEFAULT_NETWORK_PORT;
    config_.network.bind_address         = core::DEFAULT_BIND_ADDRESS;
    config_.network.max_clients          = core::DEFAULT_MAX_CLIENTS;
    config_.network.heartbeat_timeout_ms = core::DEFAULT_HEARTBEAT_TIMEOUT_MS;

    config_.usb.transport_mode   = core::DEFAULT_TRANSPORT_MODE;
    config_.usb.enabled          = core::DEFAULT_USB_ENABLED;
    config_.usb.port             = core::DEFAULT_USB_PORT;
    config_.usb.auto_adb_reverse = core::DEFAULT_USB_AUTO_ADB_REVERSE;
    config_.usb.adb_path         = core::DEFAULT_USB_ADB_PATH;
}

} // namespace audiostream::config
