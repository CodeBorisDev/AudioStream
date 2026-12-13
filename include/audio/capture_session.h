#pragma once

#include "audio/ring_buffer.h"
#include "audio/capture_statistics.h"
#include "audio/audio_format.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <memory>
#include <thread>
#include <atomic>
#include <string>
#include <future>

namespace audiostream::logger { class Logger; }

namespace audiostream::audio {

class CaptureSession {
public:
    CaptureSession(std::shared_ptr<logger::Logger> logger,
                   std::shared_ptr<RingBuffer> ringBuffer,
                   std::shared_ptr<CaptureStatistics> statistics);
    ~CaptureSession();

    CaptureSession(const CaptureSession&) = delete;
    CaptureSession& operator=(const CaptureSession&) = delete;

    // Start background capture thread on specified device ID (empty for default)
    bool Start(const std::wstring& deviceId, int bufferSizeMs);

    // Stop background capture thread
    void Stop();

    bool IsRunning() const;
    AudioFormat GetCaptureFormat() const;

private:
    void CaptureLoop(std::wstring deviceId, int bufferSizeMs, std::shared_ptr<std::promise<bool>> initPromise);
    bool InitializeWasapi(const std::wstring& deviceId, 
                          int bufferSizeMs,
                          Microsoft::WRL::ComPtr<IAudioClient>& client, 
                          Microsoft::WRL::ComPtr<IAudioCaptureClient>& captureClient,
                          WAVEFORMATEX** mixFormat);

    std::shared_ptr<logger::Logger> logger_;
    std::shared_ptr<RingBuffer> ring_buffer_;
    std::shared_ptr<CaptureStatistics> statistics_;

    std::thread capture_thread_;
    std::atomic<bool> is_running_{false};
    
    // Format detected from active device
    mutable std::mutex format_mutex_;
    AudioFormat format_;
};

} // namespace audiostream::audio
