#include "network/usb_device_bridge.h"
#include "utils/helpers.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#endif

namespace audiostream::network {

namespace {
bool IsWhitespaceChar(char ch) {
    return ch == '\r' || ch == '\n' || ch == ' ' || ch == '\t';
}

std::string SanitizeSingleLine(std::string s) {
    for (char& ch : s) {
        if (ch == '\r' || ch == '\n' || ch == '\t') {
            ch = ' ';
        }
    }
    while (!s.empty() && IsWhitespaceChar(s.back())) {
        s.pop_back();
    }
    size_t start = 0;
    while (start < s.size() && IsWhitespaceChar(s[start])) {
        ++start;
    }
    std::string trimmed = s.substr(start);
    // Collapse consecutive spaces
    std::string collapsed;
    collapsed.reserve(trimmed.size());
    bool prevSpace = false;
    for (char ch : trimmed) {
        if (ch == ' ') {
            if (!prevSpace) collapsed.push_back(ch);
            prevSpace = true;
        } else {
            collapsed.push_back(ch);
            prevSpace = false;
        }
    }
    return collapsed;
}

bool ContainsInsensitive(std::string_view haystack, std::string_view needle) {
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return it != haystack.end();
}

std::vector<std::string> FindUsbTetherIPv4s() {
    std::vector<std::string> result;
#ifdef _WIN32
    ULONG flags = GAA_FLAG_INCLUDE_PREFIX;
    ULONG bufSize = 15000;
    PIP_ADAPTER_ADDRESSES pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(malloc(bufSize));
    if (!pAddresses) return result;

    if (GetAdaptersAddresses(AF_INET, flags, nullptr, pAddresses, &bufSize) == ERROR_BUFFER_OVERFLOW) {
        free(pAddresses);
        pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(malloc(bufSize));
        if (!pAddresses) return result;
    }

    if (GetAdaptersAddresses(AF_INET, flags, nullptr, pAddresses, &bufSize) == NO_ERROR) {
        for (PIP_ADAPTER_ADDRESSES pCurr = pAddresses; pCurr; pCurr = pCurr->Next) {
            if (pCurr->OperStatus != IfOperStatusUp) continue;
            if (pCurr->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;

            std::string desc = pCurr->Description ? utils::ToNarrowString(pCurr->Description) : "";
            std::string name = pCurr->FriendlyName ? utils::ToNarrowString(pCurr->FriendlyName) : "";
            bool isUsb = ContainsInsensitive(desc, "RNDIS") ||
                         ContainsInsensitive(desc, "USB") ||
                         ContainsInsensitive(desc, "Android") ||
                         ContainsInsensitive(desc, "NCM") ||
                         ContainsInsensitive(name, "USB");

            if (!isUsb) continue;

            for (PIP_ADAPTER_UNICAST_ADDRESS pUnicast = pCurr->FirstUnicastAddress; pUnicast; pUnicast = pUnicast->Next) {
                if (pUnicast->Address.lpSockaddr && pUnicast->Address.lpSockaddr->sa_family == AF_INET) {
                    auto* sa = reinterpret_cast<sockaddr_in*>(pUnicast->Address.lpSockaddr);
                    char ipStr[INET_ADDRSTRLEN]{};
                    inet_ntop(AF_INET, &(sa->sin_addr), ipStr, sizeof(ipStr));
                    if (ipStr[0] != '\0') {
                        result.emplace_back(ipStr);
                    }
                }
            }
        }
    }
    free(pAddresses);
#endif
    return result;
}
} // namespace

UsbDeviceBridge::UsbDeviceBridge(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {}

UsbDeviceBridge::~UsbDeviceBridge() {
    StopMonitor();
    CleanupTunnels();
}

void UsbDeviceBridge::Initialize(const core::UsbConfig& config) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_  = config;
        adb_exe_ = ResolveAdbExecutable(config.adb_path);
    }

    if (logger_) {
        if (!adb_exe_.empty()) {
            logger_->Info("[UsbBridge] ADB detected at: " + adb_exe_);
        } else {
            logger_->Warn("[UsbBridge] ADB executable not found on PATH or Android SDK; install platform-tools for ADB USB Debugging.");
        }
    }
}

void UsbDeviceBridge::StartMonitor() {
    if (monitor_running_.exchange(true)) return;
    monitor_thread_ = std::thread(&UsbDeviceBridge::MonitorLoop, this);
}

void UsbDeviceBridge::StopMonitor() {
    if (!monitor_running_.exchange(false)) return;
    monitor_cv_.notify_all();
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
}

void UsbDeviceBridge::SetStreamingActive(bool active) {
    streaming_active_.store(active, std::memory_order_release);
    if (active) {
        PollDevices();
    } else {
        CleanupTunnels();
        PollDevices();
    }
    monitor_cv_.notify_all();
}

void UsbDeviceBridge::MonitorLoop() {
    PollDevices();
    while (monitor_running_.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> lock(monitor_cv_mutex_);
        monitor_cv_.wait_for(lock, std::chrono::milliseconds(1500), [this]() {
            return !monitor_running_.load(std::memory_order_acquire);
        });
        if (!monitor_running_.load(std::memory_order_acquire)) break;
        lock.unlock();
        PollDevices();
    }
}

std::string UsbDeviceBridge::ResolveAdbExecutable(const std::string& configuredPath) const {
#ifdef _WIN32
    if (!configuredPath.empty() && configuredPath != "auto") {
        if (std::filesystem::exists(configuredPath)) {
            return configuredPath;
        }
    }

    // 1. Check PATH via SearchPathW
    wchar_t foundPath[MAX_PATH]{};
    if (SearchPathW(nullptr, L"adb.exe", nullptr, MAX_PATH, foundPath, nullptr) > 0) {
        return utils::ToNarrowString(foundPath);
    }

    // 2. Check common Android SDK / standalone platform-tools locations
    std::vector<std::string> candidates;
    wchar_t localAppData[MAX_PATH]{};
    DWORD envLen = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (envLen > 0 && envLen < MAX_PATH) {
        candidates.push_back(utils::ToNarrowString(localAppData) + "\\Android\\Sdk\\platform-tools\\adb.exe");
    }
    candidates.push_back("C:\\platform-tools\\adb.exe");
    candidates.push_back("C:\\Android\\platform-tools\\adb.exe");

    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate)) {
            return candidate;
        }
    }
#else
    (void)configuredPath;
#endif
    return "";
}

bool UsbDeviceBridge::RunHiddenCommand(const std::string& cmdLine, std::string& outStdout, int timeoutMs) const {
    outStdout.clear();
#ifdef _WIN32
    SECURITY_ATTRIBUTES sa{};
    sa.nLength        = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead  = nullptr;
    HANDLE hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
        return false;
    }
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput  = hWrite;
    si.hStdError   = hWrite;

    PROCESS_INFORMATION pi{};
    std::wstring wCmd = utils::ToWideString(cmdLine);
    std::vector<wchar_t> cmdBuf(wCmd.begin(), wCmd.end());
    cmdBuf.push_back(L'\0');

    BOOL ok = CreateProcessW(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    CloseHandle(hWrite);

    if (!ok) {
        CloseHandle(hRead);
        return false;
    }

    DWORD waitRes = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(timeoutMs));
    if (waitRes == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
    }

    char buf[1024];
    DWORD bytesRead = 0;
    while (ReadFile(hRead, buf, sizeof(buf) - 1, &bytesRead, nullptr) && bytesRead > 0) {
        buf[bytesRead] = '\0';
        outStdout += buf;
    }

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(hRead);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    return (waitRes == WAIT_OBJECT_0 && exitCode == 0);
#else
    (void)cmdLine;
    (void)timeoutMs;
    return false;
#endif
}

std::vector<UsbDeviceInfo> UsbDeviceBridge::QueryAdbDevices(const std::string& adbExe) const {
    std::vector<UsbDeviceInfo> list;
    if (adbExe.empty()) return list;

    std::string stdoutText;
    std::string cmd = "\"" + adbExe + "\" devices -l";
    if (!RunHiddenCommand(cmd, stdoutText, 2000)) {
        return list;
    }

    std::istringstream iss(stdoutText);
    std::string line;
    while (std::getline(iss, line)) {
        line = SanitizeSingleLine(line);
        if (line.empty() || line.rfind("List of devices", 0) == 0 || line[0] == '*') {
            continue;
        }
        std::istringstream lineStream(line);
        std::string serial;
        std::string state;
        if (!(lineStream >> serial >> state)) {
            continue;
        }

        UsbDeviceInfo info;
        info.serial      = serial;
        info.state       = state;
        info.model       = serial;
        info.device_name = serial;
        info.is_wireless = ContainsInsensitive(serial, "_adb-tls-connect") ||
                           ContainsInsensitive(serial, "._tcp") ||
                           (serial.find(':') != std::string::npos);

        std::string token;
        while (lineStream >> token) {
            if (token.rfind("model:", 0) == 0) {
                info.model = token.substr(6);
                std::replace(info.model.begin(), info.model.end(), '_', ' ');
                info.device_name = info.model;
            } else if (token.rfind("product:", 0) == 0) {
                info.product = token.substr(8);
            } else if (token.rfind("transport_id:", 0) == 0) {
                info.transport_id = token.substr(13);
            }
        }
        list.push_back(std::move(info));
    }

    return list;
}

void UsbDeviceBridge::EnrichDeviceProperties(const std::string& adbExe, UsbDeviceInfo& dev) {
    if (adbExe.empty() || dev.serial.empty() || dev.state != "device") return;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = prop_cache_.find(dev.serial);
        if (it != prop_cache_.end()) {
            dev.manufacturer = it->second.manufacturer;
            dev.model        = it->second.model.empty() ? dev.model : it->second.model;
            dev.device_name  = it->second.device_name.empty() ? dev.device_name : it->second.device_name;
            dev.android_ver  = it->second.android_ver;
            dev.sdk_ver      = it->second.sdk_ver;
            return;
        }
    }

    std::string out;
    std::string cmd = "\"" + adbExe + "\" -s \"" + dev.serial +
                      "\" shell \"getprop ro.product.manufacturer; echo __SEP__; "
                      "getprop ro.product.model; echo __SEP__; "
                      "getprop ro.build.version.release; echo __SEP__; "
                      "getprop ro.build.version.sdk; echo __SEP__; "
                      "settings get global device_name\"";
    if (RunHiddenCommand(cmd, out, 2500)) {
        std::vector<std::string> parts;
        size_t pos = 0;
        while (true) {
            size_t next = out.find("__SEP__", pos);
            if (next == std::string::npos) {
                parts.push_back(SanitizeSingleLine(out.substr(pos)));
                break;
            }
            parts.push_back(SanitizeSingleLine(out.substr(pos, next - pos)));
            pos = next + 7;
        }
        if (parts.size() >= 1 && !parts[0].empty()) dev.manufacturer = parts[0];
        if (parts.size() >= 2 && !parts[1].empty()) dev.model        = parts[1];
        if (parts.size() >= 3 && !parts[2].empty()) dev.android_ver  = parts[2];
        if (parts.size() >= 4 && !parts[3].empty()) dev.sdk_ver      = parts[3];

        std::string friendlyName = (parts.size() >= 5) ? parts[4] : "";
        if (friendlyName == "null") friendlyName.clear();

        if (!friendlyName.empty()) {
            dev.device_name = friendlyName;
        } else if (!dev.manufacturer.empty() && !dev.model.empty()) {
            if (ContainsInsensitive(dev.model, dev.manufacturer)) {
                dev.device_name = dev.model;
            } else {
                // Capitalize first letter of manufacturer
                std::string mfg = dev.manufacturer;
                mfg[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(mfg[0])));
                dev.device_name = mfg + " " + dev.model;
            }
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    prop_cache_[dev.serial] = dev;
}

bool UsbDeviceBridge::SetupAdbReverse(const std::string& adbExe, const std::string& serial, int port) const {
    if (adbExe.empty() || serial.empty() || port <= 0) return false;
    std::string out;
    std::string portSpec = "tcp:" + std::to_string(port);
    std::string cmd = "\"" + adbExe + "\" -s \"" + serial + "\" reverse " + portSpec + " " + portSpec;
    return RunHiddenCommand(cmd, out, 2000);
}

void UsbDeviceBridge::RemoveAdbReverse(const std::string& adbExe, const std::string& serial, int port) const {
    if (adbExe.empty() || serial.empty() || port <= 0) return;
    std::string out;
    std::string portSpec = "tcp:" + std::to_string(port);
    std::string cmd = "\"" + adbExe + "\" -s \"" + serial + "\" reverse --remove " + portSpec;
    RunHiddenCommand(cmd, out, 1500);
}

void UsbDeviceBridge::PollDevices() {
    core::UsbConfig cfgCopy;
    std::string adbExeCopy;
    std::vector<std::string> prevReversed;
    std::vector<UsbDeviceInfo> prevDevices;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cfgCopy      = config_;
        adbExeCopy   = adb_exe_;
        prevReversed = reversed_serials_;
        prevDevices  = devices_;
    }

    auto tetherIps = FindUsbTetherIPv4s();
    auto adbList   = (!adbExeCopy.empty()) ? QueryAdbDevices(adbExeCopy) : std::vector<UsbDeviceInfo>{};

    bool streamActive = streaming_active_.load(std::memory_order_acquire);
    std::vector<std::string> newReversed;

    for (auto& dev : adbList) {
        if (dev.state == "device") {
            EnrichDeviceProperties(adbExeCopy, dev);

            if (cfgCopy.enabled && cfgCopy.auto_adb_reverse && streamActive) {
                bool alreadyReversed = std::find(prevReversed.begin(), prevReversed.end(), dev.serial) != prevReversed.end();
                if (alreadyReversed) {
                    dev.reverse_active = true;
                    newReversed.push_back(dev.serial);
                } else if (SetupAdbReverse(adbExeCopy, dev.serial, cfgCopy.port)) {
                    dev.reverse_active = true;
                    newReversed.push_back(dev.serial);
                    if (logger_) {
                        logger_->Info("[UsbBridge] ADB USB tunnel active (tcp:" + std::to_string(cfgCopy.port) +
                                      ") -> " + dev.device_name + " [SN: " + dev.serial + "]");
                    }
                }
            }
        }
    }

    // Log connect/disconnect state transitions
    if (logger_) {
        for (const auto& d : adbList) {
            auto it = std::find_if(prevDevices.begin(), prevDevices.end(),
                                   [&](const UsbDeviceInfo& p) { return p.serial == d.serial && p.state == d.state; });
            if (it == prevDevices.end()) {
                if (d.state == "device") {
                    logger_->Info("[UsbBridge] USB device connected: " + d.device_name +
                                  " (Android " + (d.android_ver.empty() ? "?" : d.android_ver) +
                                  ", SN: " + d.serial + ")");
                } else if (d.state == "unauthorized") {
                    logger_->Warn("[UsbBridge] USB device unauthorized (" + d.serial + ") — accept USB Debugging prompt on phone.");
                }
            }
        }
        for (const auto& p : prevDevices) {
            auto it = std::find_if(adbList.begin(), adbList.end(),
                                   [&](const UsbDeviceInfo& d) { return d.serial == p.serial; });
            if (it == adbList.end()) {
                logger_->Info("[UsbBridge] USB device disconnected: " + p.device_name + " (" + p.serial + ")");
            }
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    usb_tether_ips_   = std::move(tetherIps);
    devices_          = std::move(adbList);
    reversed_serials_ = std::move(newReversed);
}

void UsbDeviceBridge::CleanupTunnels() {
    std::string adbExeCopy;
    std::vector<std::string> serials;
    int port = 5000;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        adbExeCopy = adb_exe_;
        serials    = reversed_serials_;
        port       = config_.port;
        reversed_serials_.clear();
        for (auto& d : devices_) {
            d.reverse_active = false;
        }
    }

    for (const auto& serial : serials) {
        RemoveAdbReverse(adbExeCopy, serial, port);
    }
}

std::vector<UsbDeviceInfo> UsbDeviceBridge::GetConnectedDevices() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return devices_;
}

bool UsbDeviceBridge::HasAuthorizedUsbDevice() const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& dev : devices_) {
        if (dev.state == "device") return true;
    }
    return false;
}

bool UsbDeviceBridge::GetPrimaryDevice(UsbDeviceInfo& outDevice) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& dev : devices_) {
        if (dev.state == "device") {
            outDevice = dev;
            return true;
        }
    }
    if (!devices_.empty()) {
        outDevice = devices_.front();
        return true;
    }
    return false;
}

std::vector<std::string> UsbDeviceBridge::GetUsbTetherIPs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return usb_tether_ips_;
}

std::string UsbDeviceBridge::GetStatusSummary() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enabled && config_.transport_mode == "udp") {
        return "Disabled (UDP Mode)";
    }

    for (const auto& dev : devices_) {
        if (dev.state == "device") {
            std::string via = dev.is_wireless ? "ADB Wi-Fi" : "USB";
            return dev.reverse_active
                ? ("Connected (" + dev.device_name + " | " + via + " :" + std::to_string(config_.port) + ")")
                : ("Connected (" + dev.device_name + " | " + via + ")");
        }
    }
    for (const auto& dev : devices_) {
        if (dev.state == "unauthorized") {
            return "Unauthorized (Allow USB Debugging on phone)";
        }
        if (dev.state == "offline") {
            return "Device Offline (" + dev.serial + ")";
        }
    }
    if (!usb_tether_ips_.empty()) {
        return "USB Tether (" + usb_tether_ips_.front() + ")";
    }
    if (adb_exe_.empty()) {
        return "ADB Not Found (Install platform-tools)";
    }
    return "No USB Device Connected";
}

std::string UsbDeviceBridge::GetDeviceDisplayName() const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& dev : devices_) {
        if (dev.state == "device") {
            if (!dev.manufacturer.empty() && !ContainsInsensitive(dev.device_name, dev.manufacturer)) {
                std::string mfg = dev.manufacturer;
                mfg[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(mfg[0])));
                return mfg + " " + dev.device_name;
            }
            return dev.device_name;
        }
    }
    if (!devices_.empty()) {
        return devices_.front().device_name + " (" + devices_.front().state + ")";
    }
    return "None";
}

std::string UsbDeviceBridge::GetDeviceDetailsText() const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& dev : devices_) {
        if (dev.state == "device") {
            std::string details;
            if (!dev.android_ver.empty()) {
                details += "Android " + dev.android_ver;
                if (!dev.sdk_ver.empty()) details += " (API " + dev.sdk_ver + ")";
            }
            details += dev.is_wireless ? " | ADB Wi-Fi" : " | USB Cable";
            if (dev.reverse_active) {
                details += " | Port " + std::to_string(config_.port);
            } else {
                details += " | Ready";
            }
            if (!dev.serial.empty()) {
                details += " | " + dev.serial;
            }
            return details;
        }
    }
    if (!devices_.empty()) {
        const auto& dev = devices_.front();
        if (dev.state == "unauthorized") {
            return "Tap 'Allow USB debugging' on phone (SN: " + dev.serial + ")";
        }
        return "State: " + dev.state + " | SN: " + dev.serial;
    }
    if (!usb_tether_ips_.empty()) {
        return "USB Tether IP: " + usb_tether_ips_.front();
    }
    return "Connect phone via USB with USB Debugging ON";
}

bool UsbDeviceBridge::IsAdbAvailable() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !adb_exe_.empty();
}

std::string UsbDeviceBridge::GetAdbPath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return adb_exe_;
}

} // namespace audiostream::network
