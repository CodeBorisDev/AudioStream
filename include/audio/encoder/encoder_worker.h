#pragma once

#include "audio/processing/audio_frame_queue.h"
#include "audio/encoder/packet_queue.h"
#include "audio/encoder/opus_encoder_wrapper.h"
#include "audio/encoder/encoder_statistics.h"
#include "audio/audio_format.h"
#include "core/types.h"
#include "logger/logger.h"
#include <thread>
#include <atomic>
#include <memory>
#include <string>

namespace audiostream::audio::encoder {

enum class EncoderState {
    Idle,
    Initializing,
    Starting,
    Running,
    Stopping,
    Error
};

std::string EncoderStateToString(EncoderState state);

class EncoderWorker {
public:
    EncoderWorker(std::shared_ptr<logger::Logger> logger);
    ~EncoderWorker();

    // Initialize worker with active audio format and configuration
    bool Initialize(const AudioFormat& format, const core::EncoderConfig& config);

    // Start background encoding thread reading from pcmQueue
    bool Start(std::shared_ptr<processing::AudioFrameQueue> pcmQueue);

    // Stop background encoding thread
    void Stop();

    // Shutdown and release resources
    void Shutdown();

    // Dynamic configuration
    bool SetBitrate(int bitrateBps);

    // Getters for status & diagnostics
    EncoderState                       GetState() const;
    std::shared_ptr<EncoderStatistics> GetStatistics() const;
    std::shared_ptr<PacketQueue>       GetPacketQueue() const;

private:
    void WorkerThreadLoop(std::shared_ptr<processing::AudioFrameQueue> pcmQueue);

    std::shared_ptr<logger::Logger>             logger_;
    std::shared_ptr<EncoderStatistics>          stats_;
    std::shared_ptr<PacketQueue>                packet_queue_;
    std::shared_ptr<processing::AudioFrameQueue> active_pcm_queue_;
    std::unique_ptr<OpusEncoderWrapper>         encoder_wrapper_;

    AudioFormat                        active_format_;
    core::EncoderConfig                active_config_;
    std::atomic<EncoderState>          state_{EncoderState::Idle};
    std::atomic<bool>                  running_{false};
    uint32_t                           packet_sequence_{0}; // Wraps automatically at UINT32_MAX
    std::thread                        worker_thread_;
};

} // namespace audiostream::audio::encoder
