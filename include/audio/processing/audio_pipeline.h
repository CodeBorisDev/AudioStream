#pragma once

#include "audio/ring_buffer.h"
#include "audio/processing/audio_processor.h"
#include "audio/processing/pipeline_statistics.h"
#include "audio/processing/audio_frame_queue.h"
#include "audio/audio_format.h"
#include "logger/logger.h"
#include <thread>
#include <atomic>
#include <memory>
#include <string>

namespace audiostream::audio::processing {

enum class PipelineState {
    Idle,
    Starting,
    Running,
    Stopping,
    Error
};

std::string PipelineStateToString(PipelineState state);

class AudioPipeline {
public:
    AudioPipeline(std::shared_ptr<logger::Logger> logger);
    ~AudioPipeline();

    // Initialize pipeline with format specifications
    bool Initialize(const AudioFormat& format);

    // Start background processing worker thread reading from inputRingBuffer
    bool Start(std::shared_ptr<RingBuffer> inputRingBuffer);

    // Stop processing worker thread
    void Stop();

    // Shutdown and release resources
    void Shutdown();

    // Getters for status and diagnostics
    PipelineState                       GetState() const;
    std::shared_ptr<PipelineStatistics> GetStatistics() const;
    std::shared_ptr<AudioFrameQueue>     GetOutputQueue() const;

private:
    void PipelineThreadLoop(std::shared_ptr<RingBuffer> inputRingBuffer);

    std::shared_ptr<logger::Logger>     logger_;
    std::shared_ptr<PipelineStatistics> stats_;
    std::shared_ptr<AudioFrameQueue>    output_queue_;
    std::shared_ptr<RingBuffer>         active_input_buffer_;
    std::unique_ptr<AudioProcessor>     processor_;

    AudioFormat                          active_format_;
    std::atomic<PipelineState>          state_{PipelineState::Idle};
    std::atomic<bool>                   running_{false};
    std::thread                         worker_thread_;
};

} // namespace audiostream::audio::processing
