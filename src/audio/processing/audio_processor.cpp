#include "audio/processing/audio_processor.h"
#include <chrono>

namespace audiostream::audio::processing {

AudioProcessor::AudioProcessor(std::shared_ptr<PipelineStatistics> stats,
                               std::shared_ptr<AudioFrameQueue>     outputQueue)
    : stats_(std::move(stats)),
      output_queue_(std::move(outputQueue)) {}

void AudioProcessor::Initialize(const AudioFormat& format) {
    active_format_ = format;
    clock_.Reset();
}

bool AudioProcessor::ProcessFrame(PCMFrame& frame) {
    auto startTime = std::chrono::steady_clock::now();

    // 1. Validation Stage
    ValidationResult vRes = validator_.Validate(frame, active_format_);
    if (vRes != ValidationResult::Valid) {
        if (stats_) stats_->IncrementFramesRejected();
        return false;
    }

    // 2. Metadata Enrichment & Clock Tracking
    frame.metadata.sequence  = clock_.GetNextSequenceNumber();
    frame.metadata.format    = active_format_;
    frame.metadata.timestamp = frame.timestamp;
    
    clock_.Update(frame.timestamp, frame.frame_count, active_format_.sample_rate);

    // 3. Future DSP Stage Hooks (Volume, Resampling, Channel Remapping)
    // [Placeholders for Phase 5+]

    // 4. Output Queue Stage
    bool queued = false;
    if (output_queue_) {
        queued = output_queue_->Push(frame);
    }

    auto endTime = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::micro> elapsedUs = endTime - startTime;

    // 5. Update Statistics
    if (stats_) {
        if (queued) {
            stats_->IncrementFramesProcessed();
            stats_->SetProcessingTimeUs(elapsedUs.count());
            stats_->SetQueueMetrics(output_queue_->GetSize(), output_queue_->GetCapacity());
        } else {
            stats_->IncrementFramesRejected(); // Rejected due to full output queue
        }
    }

    return queued;
}

void AudioProcessor::Reset() {
    clock_.Reset();
    if (output_queue_) {
        output_queue_->Clear();
    }
}

} // namespace audiostream::audio::processing
