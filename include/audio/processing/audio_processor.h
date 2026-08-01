#pragma once

#include "audio/processing/frame_validator.h"
#include "audio/processing/audio_clock.h"
#include "audio/processing/pipeline_statistics.h"
#include "audio/processing/audio_frame_queue.h"
#include "audio/audio_format.h"
#include <memory>

namespace audiostream::audio::processing {

class AudioProcessor {
public:
    AudioProcessor(std::shared_ptr<PipelineStatistics> stats,
                   std::shared_ptr<AudioFrameQueue>     outputQueue);
    ~AudioProcessor() = default;

    // Initialize processor with active audio format
    void Initialize(const AudioFormat& format);

    // Process a raw frame: Validate -> Enrich Metadata -> DSP Hooks -> Push to Queue
    bool ProcessFrame(PCMFrame& frame);

    // Reset processing state
    void Reset();

    // Getters for clock and validator
    const AudioClock& GetClock() const { return clock_; }

private:
    std::shared_ptr<PipelineStatistics> stats_;
    std::shared_ptr<AudioFrameQueue>     output_queue_;
    FrameValidator                       validator_;
    AudioClock                           clock_;
    AudioFormat                          active_format_;
};

} // namespace audiostream::audio::processing
