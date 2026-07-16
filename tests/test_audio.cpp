#include "audio/ring_buffer.h"
#include "audio/capture_statistics.h"
#include "audio/audio_format.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <cstring>

namespace tests {

void TestRingBufferPushPop() {
    using namespace audiostream::audio;

    // 10 capacity, 100 bytes frame size
    RingBuffer rb(10, 100);

    assert(rb.GetSize() == 0);
    assert(rb.GetCapacity() == 10);
    assert(rb.GetFillPercentage() == 0.0f);

    std::vector<uint8_t> testData(100, 0xAB);
    uint64_t timestamp = 12345;
    uint32_t frameCount = 960;
    uint32_t sampleCount = 1920;

    // Push frame
    bool pushed = rb.Push(testData.data(), testData.size(), timestamp, frameCount, sampleCount);
    assert(pushed);
    assert(rb.GetSize() == 1);
    assert(rb.GetFillPercentage() == 10.0f);

    // Pop frame
    PCMFrame poppedFrame;
    bool popped = rb.Pop(poppedFrame);
    assert(popped);
    assert(rb.GetSize() == 0);
    assert(poppedFrame.timestamp == timestamp);
    assert(poppedFrame.frame_count == frameCount);
    assert(poppedFrame.sample_count == sampleCount);
    assert(poppedFrame.data_size == 100);
    assert(poppedFrame.data[0] == 0xAB);

    std::cout << "[PASS] RingBuffer: Push/Pop functionality works correctly\n";
}

void TestRingBufferOverrun() {
    using namespace audiostream::audio;

    // Small capacity buffer
    RingBuffer rb(3, 10);

    std::vector<uint8_t> testData(10, 0xFF);
    
    // Fill buffer
    assert(rb.Push(testData.data(), 10, 1, 10, 20));
    assert(rb.Push(testData.data(), 10, 2, 10, 20));
    assert(rb.Push(testData.data(), 10, 3, 10, 20));
    
    // This should fail (buffer full)
    bool pushedOver = rb.Push(testData.data(), 10, 4, 10, 20);
    assert(!pushedOver);
    assert(rb.GetSize() == 3);

    // Pop one to make room
    PCMFrame frame;
    assert(rb.Pop(frame));
    assert(frame.timestamp == 1);

    // Now push should work
    assert(rb.Push(testData.data(), 10, 4, 10, 20));
    assert(rb.GetSize() == 3);

    std::cout << "[PASS] RingBuffer: Overrun handling works correctly\n";
}

void TestCaptureStatisticsIncrement() {
    using namespace audiostream::audio;

    CaptureStatistics stats;
    assert(!stats.IsCapturing());
    assert(stats.GetFramesCaptured() == 0);
    assert(stats.GetFramesDropped() == 0);
    assert(stats.GetSilentFrames() == 0);

    stats.SetCapturing(true);
    assert(stats.IsCapturing());

    stats.IncrementFramesCaptured(100);
    assert(stats.GetFramesCaptured() == 100);

    stats.IncrementFramesDropped(10);
    assert(stats.GetFramesDropped() == 10);

    stats.IncrementSilentFrames(50);
    assert(stats.GetSilentFrames() == 50);

    stats.SetBufferFillPercentage(25.5f);
    assert(stats.GetBufferFillPercentage() == 25.5f);

    stats.SetDeviceName(L"Custom Speakers");
    assert(stats.GetDeviceName() == L"Custom Speakers");

    std::cout << "[PASS] CaptureStatistics: Increments and attributes update correctly\n";
}

} // namespace tests

void RunAudioTests() {
    std::cout << "\n== Windows Audio Engine Tests ==\n";
    tests::TestRingBufferPushPop();
    tests::TestRingBufferOverrun();
    tests::TestCaptureStatisticsIncrement();
    std::cout << "== All Audio Tests Passed ==\n\n";
}
