#include <initguid.h>
#include "audio/device_manager.h"
#include "logger/logger.h"
#include "audio/wasapi/wasapi_helpers.h"
#include <functiondiscoverykeys_devpkey.h>

namespace audiostream::audio {

// COM Implementation of IMMNotificationClient
class DeviceManager::NotificationClient : public IMMNotificationClient {
public:
    explicit NotificationClient(DeviceManager* parent) : parent_(parent), ref_count_(1) {}
    virtual ~NotificationClient() = default;

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    STDMETHODIMP_(ULONG) AddRef() override {
        return InterlockedIncrement(&ref_count_);
    }

    STDMETHODIMP_(ULONG) Release() override {
        ULONG count = InterlockedDecrement(&ref_count_);
        if (count == 0) {
            delete this;
        }
        return count;
    }

    // IMMNotificationClient callbacks
    STDMETHODIMP OnDeviceStateChanged(LPCWSTR /*pwstrDeviceId*/, DWORD /*dwState*/) override { return S_OK; }
    STDMETHODIMP OnDeviceAdded(LPCWSTR /*pwstrDeviceId*/) override { return S_OK; }
    STDMETHODIMP OnDeviceRemoved(LPCWSTR /*pwstrDeviceId*/) override { return S_OK; }
    
    STDMETHODIMP OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR pwstrDefaultDeviceId) override {
        if (flow == eRender && role == eConsole) {
            if (parent_) {
                parent_->OnDefaultDeviceChanged(pwstrDefaultDeviceId ? pwstrDefaultDeviceId : L"");
            }
        }
        return S_OK;
    }
    
    STDMETHODIMP OnPropertyValueChanged(LPCWSTR /*pwstrDeviceId*/, const PROPERTYKEY /*key*/) override { return S_OK; }

private:
    DeviceManager* parent_;
    ULONG ref_count_;
};

DeviceManager::DeviceManager(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {}

DeviceManager::~DeviceManager() {
    Shutdown();
}

bool DeviceManager::Initialize() {
    if (initialized_) return true;

    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(enumerator_.GetAddressOf())
    );

    if (FAILED(hr)) {
        if (logger_) {
            logger_->Error("[DeviceManager] Failed to create MMDeviceEnumerator: " + wasapi::GetHResultString(hr));
        }
        return false;
    }

    // Create and register endpoint notification client using Attach (ref count starts at 1)
    client_.Attach(new NotificationClient(this));
    hr = enumerator_->RegisterEndpointNotificationCallback(client_.Get());
    if (FAILED(hr)) {
        if (logger_) {
            logger_->Warn("[DeviceManager] Failed to register endpoint notifications callback: " + wasapi::GetHResultString(hr));
        }
    }

    initialized_ = true;
    if (logger_) {
        logger_->Info("[DeviceManager] Subsystem initialized successfully.");
    }
    return true;
}

void DeviceManager::Shutdown() {
    if (!initialized_) return;

    if (enumerator_ && client_) {
        enumerator_->UnregisterEndpointNotificationCallback(client_.Get());
    }

    client_.Reset();
    enumerator_.Reset();
    initialized_ = false;

    if (logger_) {
        logger_->Info("[DeviceManager] Subsystem shutdown completed.");
    }
}

std::vector<AudioDeviceInfo> DeviceManager::EnumerateDevices() {
    std::vector<AudioDeviceInfo> list;
    if (!initialized_) return list;

    Microsoft::WRL::ComPtr<IMMDeviceCollection> collection;
    HRESULT hr = enumerator_->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, collection.GetAddressOf());
    if (FAILED(hr)) return list;

    UINT count = 0;
    collection->GetCount(&count);

    // Get default device ID to check is_default
    std::wstring defaultId = L"";
    Microsoft::WRL::ComPtr<IMMDevice> defaultDevice;
    hr = enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, defaultDevice.GetAddressOf());
    if (SUCCEEDED(hr)) {
        LPWSTR defaultIdRaw = nullptr;
        if (SUCCEEDED(defaultDevice->GetId(&defaultIdRaw))) {
            defaultId = defaultIdRaw;
            CoTaskMemFree(defaultIdRaw);
        }
    }

    for (UINT i = 0; i < count; ++i) {
        Microsoft::WRL::ComPtr<IMMDevice> device;
        if (SUCCEEDED(collection->Item(i, device.GetAddressOf()))) {
            LPWSTR idRaw = nullptr;
            if (SUCCEEDED(device->GetId(&idRaw))) {
                AudioDeviceInfo info;
                info.id = idRaw;
                info.name = GetDeviceFriendlyName(device);
                info.is_default = (info.id == defaultId);
                list.push_back(info);
                CoTaskMemFree(idRaw);
            }
        }
    }

    return list;
}

AudioDeviceInfo DeviceManager::GetDefaultDevice() {
    AudioDeviceInfo info;
    info.id = L"";
    info.name = L"No Default Device";
    info.is_default = false;

    if (!initialized_) return info;

    Microsoft::WRL::ComPtr<IMMDevice> device;
    HRESULT hr = enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, device.GetAddressOf());
    if (FAILED(hr)) {
        if (logger_) {
            logger_->Error("[DeviceManager] Failed to get default render endpoint: " + wasapi::GetHResultString(hr));
        }
        return info;
    }

    LPWSTR idRaw = nullptr;
    if (SUCCEEDED(device->GetId(&idRaw))) {
        info.id = idRaw;
        info.name = GetDeviceFriendlyName(device);
        info.is_default = true;
        CoTaskMemFree(idRaw);
    }
    return info;
}

std::wstring DeviceManager::GetDeviceFriendlyName(const Microsoft::WRL::ComPtr<IMMDevice>& device) {
    if (!device) return L"Unknown Device";

    Microsoft::WRL::ComPtr<IPropertyStore> store;
    HRESULT hr = device->OpenPropertyStore(STGM_READ, store.GetAddressOf());
    if (FAILED(hr)) return L"Unknown Device";

    PROPVARIANT prop;
    PropVariantInit(&prop);
    hr = store->GetValue(PKEY_Device_FriendlyName, &prop);
    
    std::wstring name = L"Unknown Device";
    if (SUCCEEDED(hr) && prop.vt == VT_LPWSTR) {
        name = prop.pwszVal;
    }
    PropVariantClear(&prop);

    return name;
}

void DeviceManager::SetDeviceChangeCallback(std::function<void(const std::wstring& newDefaultId)> callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    change_callback_ = callback;
}

void DeviceManager::OnDefaultDeviceChanged(const std::wstring& deviceId) {
    std::function<void(const std::wstring&)> cb;
    {
        std::lock_guard<std::mutex> lock(callback_mutex_);
        cb = change_callback_;
    }
    if (cb) {
        cb(deviceId);
    }
}

} // namespace audiostream::audio
