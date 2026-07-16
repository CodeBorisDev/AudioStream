#pragma once

#include <windows.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <functional>
#include <mutex>
#include <memory>

namespace audiostream::logger { class Logger; }

namespace audiostream::audio {

struct AudioDeviceInfo {
    std::wstring id;
    std::wstring name;
    bool is_default = false;
};

class DeviceManager {
public:
    explicit DeviceManager(std::shared_ptr<logger::Logger> logger);
    ~DeviceManager();

    DeviceManager(const DeviceManager&) = delete;
    DeviceManager& operator=(const DeviceManager&) = delete;

    bool Initialize();
    void Shutdown();

    // Device enumeration
    std::vector<AudioDeviceInfo> EnumerateDevices();
    
    // Fetch current active default audio output device
    AudioDeviceInfo GetDefaultDevice();

    // Expose device friendly name
    std::wstring GetDeviceFriendlyName(const Microsoft::WRL::ComPtr<IMMDevice>& device);

    // Register callback for default device change notifications
    void SetDeviceChangeCallback(std::function<void(const std::wstring& newDefaultId)> callback);

private:
    class NotificationClient;
    void OnDefaultDeviceChanged(const std::wstring& deviceId);

    std::shared_ptr<logger::Logger> logger_;
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator_;
    Microsoft::WRL::ComPtr<NotificationClient> client_;
    
    std::mutex callback_mutex_;
    std::function<void(const std::wstring&)> change_callback_;
    bool initialized_ = false;
};

} // namespace audiostream::audio
