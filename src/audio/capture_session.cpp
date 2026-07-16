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

    is_running_ = true;
    capture_thread_ = std::thread(&CaptureSession::CaptureLoop, this, deviceId, bufferSizeMs);

    if (logger_) {
        logger_->Info("[CaptureSession] Capture thread spawned successfully.");
    }
    return true;
}

void CaptureSession::Stop() {
    if (!is_running_) return;

    is_running_ = false;
    if (capture_thread_.joinable()) {
        capture_thread_.join();
    }

    if (logger_) {
        logger_->Info("[CaptureSession] Capture thread joined cleanly.");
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

    // Expose device friendly name in stats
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

    // Capture stats formatting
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

    // Initialize in Loopback mode (shared)
    REFERENCE_TIME bufferDuration = static_cast<REFERENCE_TIME>(bufferSizeMs) * 10000; // ms to 100-nanoseconds
    hr = client->Initialize(
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK,
        bufferDuration,
        0,
        *mixFormat,
        nullptr
    );
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] Initialize failed: " + wasapi::GetHResultString(hr));
        return false;
    }

    hr = client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(captureClient.GetAddressOf()));
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] GetService IAudioCaptureClient failed: " + wasapi::GetHResultString(hr));
        return false;
    }

    return true;
}

void CaptureSession::CaptureLoop(std::wstring deviceId, int bufferSizeMs) {
    // 1. Initialize COM on this background thread
    wasapi::ComInitializer com;
    if (!com.IsInitialized()) {
        if (logger_) logger_->Error("[CaptureSession] COM Initialization failed inside loop.");
        is_running_ = false;
        return;
    }

    Microsoft::WRL::ComPtr<IAudioClient> client;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> captureClient;
    WAVEFORMATEX* mixFormat = nullptr;

    if (!InitializeWasapi(deviceId, bufferSizeMs, client, captureClient, &mixFormat)) {
        is_running_ = false;
        return;
    }

    HRESULT hr = client->Start();
    if (FAILED(hr)) {
        if (logger_) logger_->Error("[CaptureSession] Failed to start IAudioClient: " + wasapi::GetHResultString(hr));
        CoTaskMemFree(mixFormat);
        is_running_ = false;
        return;
    }

    if (logger_) logger_->Info("[CaptureSession] WASAPI Capture Loop started successfully.");
    statistics_->SetCapturing(true);

    auto startTime = std::chrono::steady_clock::now();

    // Max preallocated silent block representation
    std::vector<uint8_t> silentBuffer;

    while (is_running_) {
        UINT32 nextPacketSize = 0;
        hr = captureClient->GetNextPacketSize(&nextPacketSize);
        if (FAILED(hr)) {
            if (logger_ && hr != AUDCLNT_E_DEVICE_INVALIDATED) {
                logger_->Warn("[CaptureSession] GetNextPacketSize failed: " + wasapi::GetHResultString(hr));
            }
            if (hr == AUDCLNT_E_DEVICE_INVALIDATED) break; // Recover/Exit on disconnect
        }

        if (nextPacketSize == 0) {
            // Buffer empty, wait half of the requested buffer duration to keep CPU low
            std::this_thread::sleep_for(std::chrono::milliseconds(bufferSizeMs / 2));
            continue;
        }

        BYTE* pData = nullptr;
        UINT32 numFramesToRead = 0;
        DWORD dwFlags = 0;
        UINT64 devicePosition = 0;
        UINT64 qpcPosition = 0;

        hr = captureClient->GetBuffer(&pData, &numFramesToRead, &dwFlags, &devicePosition, &qpcPosition);
        if (FAILED(hr)) {
            if (logger_ && hr != AUDCLNT_E_DEVICE_INVALIDATED) {
                logger_->Warn("[CaptureSession] GetBuffer failed: " + wasapi::GetHResultString(hr));
            }
            if (hr == AUDCLNT_E_DEVICE_INVALIDATED) break;
            continue;
        }

        size_t bytesPerFrame = mixFormat->nBlockAlign;
        size_t dataSizeBytes = numFramesToRead * bytesPerFrame;
        uint32_t sampleCount = numFramesToRead * mixFormat->nChannels;

        bool pushed = false;
        if (dwFlags & AUDCLNT_BUFFERFLAGS_SILENT) {
            // Handle silence packets by padding buffer with zeros
            if (silentBuffer.size() < dataSizeBytes) {
                silentBuffer.resize(dataSizeBytes, 0);
            }
            pushed = ring_buffer_->Push(silentBuffer.data(), dataSizeBytes, qpcPosition, numFramesToRead, sampleCount);
            if (pushed) {
                statistics_->IncrementSilentFrames(numFramesToRead);
            }
        } else {
            pushed = ring_buffer_->Push(pData, dataSizeBytes, qpcPosition, numFramesToRead, sampleCount);
        }

        if (pushed) {
            statistics_->IncrementFramesCaptured(numFramesToRead);
        } else {
            statistics_->IncrementFramesDropped(numFramesToRead);
        }

        // Release buffer immediately
        captureClient->ReleaseBuffer(numFramesToRead);

        // Update fill rate and capture duration stats
        statistics_->SetBufferFillPercentage(ring_buffer_->GetFillPercentage());
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime).count();
        statistics_->SetCaptureDurationSeconds(static_cast<double>(elapsed) / 1000.0);
    }

    client->Stop();
    CoTaskMemFree(mixFormat);

    statistics_->SetCapturing(false);
    is_running_ = false;
    if (logger_) {
        logger_->Info("[CaptureSession] WASAPI Capture Loop terminated cleanly.");
    }
}

} // namespace audiostream::audio
