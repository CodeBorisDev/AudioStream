#include "audio/processing/frame_validator.h"
#include "audio/processing/audio_clock.h"
#include "audio/processing/audio_frame_queue.h"
#include "audio/processing/pipeline_statistics.h"
#include "audio/processing/audio_processor.h"
#include "audio/processing/audio_pipeline.h"
#include "audio/ring_buffer.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>

namespace tests {

void TestFrameValidator() {
    using namespace audiostream::audio;
    using namespace audiostream::audio::processing;

    FrameValidator validator;
    AudioFormat fmt(48000, 2, 16, SampleFormat::PcmInt16); // block_align = 4

    PCMFrame validFrame;
    validFrame.timestamp = 1000;
    validFrame.frame_count = 480;
    validFrame.sample_count = 960;
    validFrame.data_size = 480 * 4; // 1920 bytes
    validFrame.data.resize(validFrame.data_size, 0x12);

    assert(validator.Validate(validFrame, fmt) == ValidationResult::Valid);

    // Test Empty Frame
    PCMFrame emptyFrame = validFrame;
    emptyFrame.data_size = 0;
    assert(validator.Validate(emptyFrame, fmt) == ValidationResult::EmptyFrame);

    // Test Invalid Timestamp
    PCMFrame badTimeFrame = validFrame;
    badTimeFrame.timestamp = 0;
    badTimeFrame.metadata.timestamp = 0;
    assert(validator.Validate(badTimeFrame, fmt) == ValidationResult::InvalidTimestamp);

    // Test Corrupted Frame Size
    PCMFrame corruptFrame = validFrame;
    corruptFrame.data_size = 100;
    assert(validator.Validate(corruptFrame, fmt) == ValidationResult::CorruptedFrameSize);

    std::cout << "[PASS] FrameValidator: Validated correct and invalid PCM frame scenarios\n";
}

void TestAudioClockDrift() {
    using namespace audiostream::audio::processing;

    AudioClock clock;
    clock.Reset();

    assert(clock.GetElapsedSystemTimeSeconds() >= 0.0);
    assert(clock.GetAccumulatedAudioTimeSeconds() == 0.0);

    // Simulate 48000 frames at 48kHz (1.0 second of audio)
    clock.Update(1000, 48000, 48000);
    assert(clock.GetAccumulatedAudioTimeSeconds() == 1.0);
    assert(clock.GetNextSequenceNumber() == 0);
    assert(clock.GetNextSequenceNumber() == 1);

    std::cout << "[PASS] AudioClock: Steady clock timing and sequence numbers update accurately\n";
}

void TestAudioFrameQueueSPSC() {
    using namespace audiostream::audio;
    using namespace audiostream::audio::processing;

    AudioFrameQueue queue(5);
    assert(queue.GetCapacity() == 5);
    assert(queue.GetSize() == 0);
    assert(queue.GetAvailableSlots() == 5);
    assert(queue.IsEmpty());

    PCMFrame f;
    f.timestamp = 1;
    f.data_size = 10;
    f.data.resize(10, 0xAA);

    for (int i = 0; i < 5; ++i) {
        f.timestamp = i + 1;
        assert(queue.Push(f));
    }

    assert(queue.IsFull());
    assert(queue.GetSize() == 5);
    assert(!queue.Push(f)); // Overflow prevented

    PCMFrame popped;
    assert(queue.Pop(popped));
    assert(popped.timestamp == 1);
    assert(queue.GetSize() == 4);

    queue.Clear();
    assert(queue.IsEmpty());

    std::cout << "[PASS] AudioFrameQueue: SPSC push, pop, capacity and overflow behavior verified\n";
}

void TestAudioPipelineEndToEnd() {
    using namespace audiostream::audio;
    using namespace audiostream::audio::processing;

    auto ringBuffer = std::make_shared<RingBuffer>(10, 1024);
    AudioPipeline pipeline(nullptr);

    AudioFormat fmt(48000, 2, 16, SampleFormat::PcmInt16);
    assert(pipeline.Initialize(fmt));
    assert(pipeline.GetState() == PipelineState::Idle);

    assert(pipeline.Start(ringBuffer));
    assert(pipeline.GetState() == PipelineState::Running);

    // Push 3 valid frames into RingBuffer for pipeline worker thread to consume
    std::vector<uint8_t> dummyBytes(480 * 4, 0x7F);
    for (int i = 0; i < 3; ++i) {
        assert(ringBuffer->Push(dummyBytes.data(), dummyBytes.size(), 1000 + i * 20, 480, 960));
    }

    // Wait briefly for worker thread loop
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    auto stats = pipeline.GetStatistics();
    assert(stats != nullptr);
    assert(stats->GetFramesProcessed() == 3);
    assert(stats->GetFramesRejected() == 0);

    auto outQueue = pipeline.GetOutputQueue();
    assert(outQueue != nullptr);
    assert(outQueue->GetSize() == 3);

    PCMFrame outFrame;
    assert(outQueue->Pop(outFrame));
    assert(outFrame.metadata.sequence == 0);

    pipeline.Stop();
    assert(pipeline.GetState() == PipelineState::Idle);

    std::cout << "[PASS] AudioPipeline: End-to-end frame processing from RingBuffer to AudioFrameQueue verified\n";
}

} // namespace tests

void RunAudioPipelineTests() {
    std::cout << "\n== Audio Processing Pipeline Tests ==\n";
    tests::TestFrameValidator();
    tests::TestAudioClockDrift();
    tests::TestAudioFrameQueueSPSC();
    tests::TestAudioPipelineEndToEnd();
    std::cout << "== All Audio Pipeline Tests Passed ==\n\n";
}
