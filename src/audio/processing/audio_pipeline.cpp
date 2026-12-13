#include "audio/processing/audio_pipeline.h"
#include <chrono>

namespace audiostream::audio::processing {

std::string PipelineStateToString(PipelineState state) {
    switch (state) {
        case PipelineState::Idle:     return "Idle";
        case PipelineState::Starting: return "Starting";
        case PipelineState::Running:  return "Running";
        case PipelineState::Stopping: return "Stopping";
        case PipelineState::Error:    return "Error";
        default:                      return "Unknown";
    }
}

AudioPipeline::AudioPipeline(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    stats_        = std::make_shared<PipelineStatistics>();
    output_queue_ = std::make_shared<AudioFrameQueue>(250);
    processor_    = std::make_unique<AudioProcessor>(stats_, output_queue_);
}

AudioPipeline::~AudioPipeline() {
    Shutdown();
}

bool AudioPipeline::Initialize(const AudioFormat& format) {
    active_format_ = format;
    if (processor_) {
        processor_->Initialize(format);
    }
    if (logger_) {
        logger_->Info("[AudioPipeline] Initialized with format: " + std::to_string(format.sample_rate) + "Hz, "
                      + std::to_string(format.channels) + "ch");
    }
    return true;
}

bool AudioPipeline::Start(std::shared_ptr<RingBuffer> inputRingBuffer) {
    if (running_.load()) {
        if (logger_) logger_->Warn("[AudioPipeline] Already running.");
        return true;
    }

    if (!inputRingBuffer) {
        if (logger_) logger_->Error("[AudioPipeline] Cannot start: Invalid RingBuffer.");
        state_.store(PipelineState::Error);
        return false;
    }

    state_.store(PipelineState::Starting);
    running_.store(true);
    active_input_buffer_ = inputRingBuffer;

    if (stats_) stats_->Reset();
    if (processor_) processor_->Reset();

    try {
        worker_thread_ = std::thread(&AudioPipeline::PipelineThreadLoop, this, inputRingBuffer);
        state_.store(PipelineState::Running);
        if (logger_) logger_->Info("[AudioPipeline] Processing worker thread started successfully.");
        return true;
    } catch (const std::exception& ex) {
        running_.store(false);
        state_.store(PipelineState::Error);
        if (logger_) logger_->Error(std::string("[AudioPipeline] Failed to spawn worker thread: ") + ex.what());
        return false;
    }
}

void AudioPipeline::Stop() {
    if (!running_.load()) return;

    state_.store(PipelineState::Stopping);
    running_.store(false);
    if (active_input_buffer_) active_input_buffer_->Wake();

    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
    active_input_buffer_.reset();

    state_.store(PipelineState::Idle);
    if (logger_) logger_->Info("[AudioPipeline] Pipeline stopped cleanly.");
}

void AudioPipeline::Shutdown() {
    Stop();
}

PipelineState AudioPipeline::GetState() const {
    return state_.load(std::memory_order_relaxed);
}

std::shared_ptr<PipelineStatistics> AudioPipeline::GetStatistics() const {
    return stats_;
}

std::shared_ptr<AudioFrameQueue> AudioPipeline::GetOutputQueue() const {
    return output_queue_;
}

void AudioPipeline::PipelineThreadLoop(std::shared_ptr<RingBuffer> inputRingBuffer) {
    PCMFrame frame;

    while (running_.load(std::memory_order_relaxed)) {
        if (inputRingBuffer->Pop(frame)) {
            // Process frame through AudioProcessor immediately
            processor_->ProcessFrame(frame);
        } else {
            // Block briefly until RingBuffer receives new frames or Stop() wakes us
            inputRingBuffer->WaitForData(std::chrono::milliseconds(5));
        }
    }
}

} // namespace audiostream::audio::processing
