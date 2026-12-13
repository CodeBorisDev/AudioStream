#pragma once

#include "core/types.h"
#include "logger/logger.h"
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace audiostream::network {

struct UsbDeviceInfo {
    std::string serial;
    std::string manufacturer;
    std::string model;
    std::string device_name;  // Friendly market/user name (e.g., "Samsung Galaxy S23")
    std::string android_ver;  // e.g., "14"
    std::string sdk_ver;      // e.g., "34"
    std::string product;      // e.g., "panther"
    std::string transport_id;
    std::string state;        // "device", "unauthorized", "offline"
    bool        is_wireless{false};
    bool        reverse_active{false};
};

class UsbDeviceBridge {
public:
    explicit UsbDeviceBridge(std::shared_ptr<logger::Logger> logger);
    ~UsbDeviceBridge();

    // Configure ADB discovery & port forwarding
    void Initialize(const core::UsbConfig& config);

    // Start/stop always-on USB device detection monitor (runs even before streaming starts)
    void StartMonitor();
    void StopMonitor();

    // Controls whether `adb reverse` tunnels should be actively maintained
    void SetStreamingActive(bool active);

    // Poll connected USB devices (ADB + USB RNDIS Tethering) and apply `adb reverse` when streaming
    void PollDevices();

    // Remove active `adb reverse` tunnels created by this session
    void CleanupTunnels();

    // Thread-safe status snapshots for UI & diagnostics
    std::vector<UsbDeviceInfo> GetConnectedDevices() const;
    bool                       HasAuthorizedUsbDevice() const;
    bool                       GetPrimaryDevice(UsbDeviceInfo& outDevice) const;
    std::vector<std::string>   GetUsbTetherIPs() const;
    std::string                GetStatusSummary() const;
    std::string                GetDeviceDisplayName() const;
    std::string                GetDeviceDetailsText() const;
    bool                       IsAdbAvailable() const;
    std::string                GetAdbPath() const;

private:
    std::string ResolveAdbExecutable(const std::string& configuredPath) const;
    bool        RunHiddenCommand(const std::string& cmdLine, std::string& outStdout, int timeoutMs = 2000) const;
    std::vector<UsbDeviceInfo> QueryAdbDevices(const std::string& adbExe) const;
    void        EnrichDeviceProperties(const std::string& adbExe, UsbDeviceInfo& dev);
    bool        SetupAdbReverse(const std::string& adbExe, const std::string& serial, int port) const;
    void        RemoveAdbReverse(const std::string& adbExe, const std::string& serial, int port) const;
    void        MonitorLoop();

    std::shared_ptr<logger::Logger> logger_;
    core::UsbConfig                 config_;
    std::string                     adb_exe_;

    mutable std::mutex                         mutex_;
    std::vector<UsbDeviceInfo>                 devices_;
    std::vector<std::string>                   usb_tether_ips_;
    std::vector<std::string>                   reversed_serials_;
    std::unordered_map<std::string, UsbDeviceInfo> prop_cache_;

    std::atomic<bool>       streaming_active_{false};
    std::atomic<bool>       monitor_running_{false};
    std::thread             monitor_thread_;
    std::mutex              monitor_cv_mutex_;
    std::condition_variable monitor_cv_;
};

} // namespace audiostream::network
