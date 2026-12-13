#include <initguid.h>
#include <windows.h>

// Instantiating standard GUIDs manually to satisfy MinGW linker references
DEFINE_GUID(KSDATAFORMAT_SUBTYPE_PCM,        0x00000001, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);
DEFINE_GUID(KSDATAFORMAT_SUBTYPE_IEEE_FLOAT, 0x00000003, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);

#include "audio/capture_session.h"
#include "logger/logger.h"
#include "audio/wasapi/wasapi_helpers.h"
#include "audio/wasapi/com_initializer.h"
#include <objbase.h>
#include <functiondiscoverykeys_devpkey.h>
#include <chrono>

namespace audiostream::audio {

CaptureSession::CaptureSession(std::shared_ptr<logger::Logger> logger,
                               std::shared_ptr<RingBuffer> ringBuffer,
                               std::shared_ptr<CaptureStatistics> statistics)
    : logger_(std::move(logger)),
      ring_buffer_(std::move(ringBuffer)),
      statistics_(std::move(statistics)) {}

CaptureSession::~CaptureSession() {
    Stop();
}

bool CaptureSession::Start(const std::wstring& deviceId, int bufferSizeMs) {
    if (is_running_) return true;

    auto initPromise = std::make_shared<std::promise<bool>>();
    std::future<bool> initFuture = initPromise->get_future();

    is_running_ = true;
    capture_thread_ = std::thread(&CaptureSession::CaptureLoop, this, deviceId, bufferSizeMs, initPromise);

    // Wait for WASAPI initialization and IAudioClient::Start() to succeed or fail
    if (!initFuture.get()) {
        is_running_ = false;
        if (capture_thread_.joinable()) {
            capture_thread_.join();
        }
        if (logger_) {
            logger_->Error("[CaptureSession] Capture initialization failed; thread aborted.");
        }
        return false;
    }

    if (logger_) {
        logger_->Info("[CaptureSession] Capture thread started and WASAPI active.");
    }
    return true;
}

void CaptureSession::Stop() {
    is_running_ = false;
    if (capture_thread_.joinable()) {
        capture_thread_.join();
        if (logger_) {
            logger_->Info("[CaptureSession] Capture thread joined cleanly.");
        }
    }
}

bool CaptureSession::IsRunning() const {
    return is_running_;
}

AudioFormat CaptureSession::GetCaptureFormat() const {
    std::lock_guard<std::mutex> lock(format_mutex_);
    return format_;
}

bool CaptureSession::InitializeWasapi(const std::wstring& deviceId, 
                                      int bufferSizeMs,
                                      Microsoft::WRL::ComPtr<IAudioClient>& client, 
                                      Microsoft::WRL::ComPtr<IAudioCaptureClient>& captureClient,
                                      WAVEFORMATEX** mixFormat) {
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(enumerator.GetAddressOf())
    );
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] CoCreateInstance MMDeviceEnumerator failed: " + wasapi::GetHResultString(hr));
        return false;
    }

    Microsoft::WRL::ComPtr<IMMDevice> device;
    if (deviceId.empty() || deviceId == L"default") {
        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.GetAddressOf());
        if (FAILED(hr)) {
            if (logger_) logger_->Error("[CaptureSession] GetDefaultAudioEndpoint failed: " + wasapi::GetHResultString(hr));
            return false;
        }
    } else {
        hr = enumerator->GetDevice(deviceId.c_str(), device.GetAddressOf());
        if (FAILED(hr)) {
            if (logger_) logger_->Error("[CaptureSession] GetDevice failed for ID: " + wasapi::GetHResultString(hr));
            return false;
        }
    }

    Microsoft::WRL::ComPtr<IPropertyStore> store;
    if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, store.GetAddressOf()))) {
        PROPVARIANT prop;
        PropVariantInit(&prop);
        if (SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &prop)) && prop.vt == VT_LPWSTR) {
            statistics_->SetDeviceName(prop.pwszVal);
        }
        PropVariantClear(&prop);
    }

    hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf()));
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] Activate IAudioClient failed: " + wasapi::GetHResultString(hr));
        return false;
    }

    hr = client->GetMixFormat(mixFormat);
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] GetMixFormat failed: " + wasapi::GetHResultString(hr));
        return false;
    }

    AudioFormat fmt;
    fmt.sample_rate = (*mixFormat)->nSamplesPerSec;
    fmt.channels = (*mixFormat)->nChannels;
    fmt.bits_per_sample = (*mixFormat)->wBitsPerSample;
    fmt.block_align = (*mixFormat)->nBlockAlign;

    if ((*mixFormat)->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        auto ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(*mixFormat);
        fmt.channel_mask = ext->dwChannelMask;
        if (ext->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) {
            fmt.sample_format = SampleFormat::PcmFloat32;
        } else if (ext->SubFormat == KSDATAFORMAT_SUBTYPE_PCM) {
            if (fmt.bits_per_sample == 16) {
                fmt.sample_format = SampleFormat::PcmInt16;
            } else {
                fmt.sample_format = SampleFormat::Unknown;
            }
        }
    } else {
        if ((*mixFormat)->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
            fmt.sample_format = SampleFormat::PcmFloat32;
        } else if ((*mixFormat)->wFormatTag == WAVE_FORMAT_PCM && fmt.bits_per_sample == 16) {
            fmt.sample_format = SampleFormat::PcmInt16;
        } else {
            fmt.sample_format = SampleFormat::Unknown;
        }
    }

    {
        std::lock_guard<std::mutex> lock(format_mutex_);
        format_ = fmt;
    }

    statistics_->SetSampleRate(fmt.sample_rate);
    statistics_->SetChannels(fmt.channels);

    // Initialize WASAPI in Event-Driven Loopback Mode (AUDCLNT_STREAMFLAGS_EVENTCALLBACK)
    REFERENCE_TIME bufferDuration = static_cast<REFERENCE_TIME>(bufferSizeMs) * 10000; // ms to 100-nanoseconds
    hr = client->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
        bufferDuration,
        0,
        *mixFormat,
        nullptr
    );
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] Initialize Event-Driven WASAPI failed: " + wasapi::GetHResultString(hr));
        CoTaskMemFree(*mixFormat);
        *mixFormat = nullptr;
        return false;
    }

    hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(captureClient.GetAddressOf()));
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] GetService IAudioCaptureClient failed: " + wasapi::GetHResultString(hr));
        CoTaskMemFree(*mixFormat);
        *mixFormat = nullptr;
        return false;
    }

    return true;
}

void CaptureSession::CaptureLoop(std::wstring deviceId, int bufferSizeMs, std::shared_ptr<std::promise<bool>> initPromise) {
    auto signalInit = [&](bool ok) {
        if (initPromise) {
            initPromise->set_value(ok);
            initPromise.reset();
        }
    };

    wasapi::ComInitializer com;
    if (!com.IsInitialized()) {
        if (logger_) logger_->Error("[CaptureSession] COM Initialization failed inside loop.");
        is_running_ = false;
        signalInit(false);
        return;
    }

    Microsoft::WRL::ComPtr<IAudioClient> client;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> captureClient;
    WAVEFORMATEX* mixFormat = nullptr;

    if (!InitializeWasapi(deviceId, bufferSizeMs, client, captureClient, &mixFormat)) {
        is_running_ = false;
        signalInit(false);
        return;
    }

    struct MixFormatGuard {
        WAVEFORMATEX* ptr;
        ~MixFormatGuard() { if (ptr) CoTaskMemFree(ptr); }
    } mixGuard{mixFormat};

    // Create high-resolution Windows event handle for hardware zero-sleep WASAPI notifications
    HANDLE hEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!hEvent) {
        if (logger_) logger_->Error("[CaptureSession] CreateEvent failed for WASAPI loopback.");
        is_running_ = false;
        signalInit(false);
        return;
    }

    HRESULT hr = client->SetEventHandle(hEvent);
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] SetEventHandle failed: " + wasapi::GetHResultString(hr));
        CloseHandle(hEvent);
        is_running_ = false;
        signalInit(false);
        return;
    }

    hr = client->Start();
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] Failed to start IAudioClient: " + wasapi::GetHResultString(hr));
        CloseHandle(hEvent);
        is_running_ = false;
        signalInit(false);
        return;
    }

    signalInit(true);
    if (logger_) logger_->Info("[CaptureSession] Event-Driven WASAPI Zero-Sleep Capture Loop started successfully.");
    statistics_->SetCapturing(true);

    auto startTime = std::chrono::steady_clock::now();
    std::vector<uint8_t> silentBuffer;

    while (is_running_) {
        // Wait for WASAPI hardware event notification with 20ms fallback timeout
        DWORD waitResult = WaitForSingleObject(hEvent, 20);
        if (!is_running_) break;

        if (waitResult != WAIT_OBJECT_0 && waitResult != WAIT_TIMEOUT) {
            continue;
        }

        // Drain all available WASAPI packets immediately upon event signal
        UINT32 nextPacketSize = 0;
        while (is_running_ && SUCCEEDED(captureClient->GetNextPacketSize(&nextPacketSize)) && nextPacketSize > 0) {
            BYTE* pData = nullptr;
            UINT32 numFramesToRead = 0;
            DWORD dwFlags = 0;
            UINT64 devicePosition = 0;
            UINT64 qpcPosition = 0;

            hr = captureClient->GetBuffer(&pData, &numFramesToRead, &dwFlags, &devicePosition, &qpcPosition);
            if (FAILED(hr)) {
                if (hr == AUDCLNT_E_DEVICE_INVALIDATED) {
                    is_running_ = false;
                    break;
                }
                continue;
            }

            size_t bytesPerFrame = mixFormat->nBlockAlign;
            size_t dataSizeBytes = numFramesToRead * bytesPerFrame;
            uint32_t sampleCount = numFramesToRead * mixFormat->nChannels;
            uint64_t frameTimestamp = (qpcPosition > 0)
                ? qpcPosition
                : static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());

            bool pushed = false;
            if (dwFlags & AUDCLNT_BUFFERFLAGS_SILENT) {
                if (silentBuffer.size() < dataSizeBytes) {
                    silentBuffer.resize(dataSizeBytes, 0);
                }
                pushed = ring_buffer_->Push(silentBuffer.data(), dataSizeBytes, frameTimestamp, numFramesToRead, sampleCount);
                if (pushed) {
                    statistics_->IncrementSilentFrames(numFramesToRead);
                }
            } else {
                pushed = ring_buffer_->Push(pData, dataSizeBytes, frameTimestamp, numFramesToRead, sampleCount);
            }

            if (pushed) {
                statistics_->IncrementFramesCaptured(numFramesToRead);
            } else {
                statistics_->IncrementFramesDropped(numFramesToRead);
            }

            captureClient->ReleaseBuffer(numFramesToRead);

            statistics_->SetBufferFillPercentage(ring_buffer_->GetFillPercentage());
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime).count();
            statistics_->SetCaptureDurationSeconds(static_cast<double>(elapsed) / 1000.0);
        }
    }

    client->Stop();
    CloseHandle(hEvent);

    statistics_->SetCapturing(false);
    is_running_ = false;
    if (logger_) {
        logger_->Info("[CaptureSession] WASAPI Capture Loop terminated cleanly.");
    }
}

} // namespace audiostream::audio
