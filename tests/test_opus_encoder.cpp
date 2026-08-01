#include "audio/encoder/encoded_packet.h"
#include "audio/encoder/packet_queue.h"
#include "audio/encoder/encoder_statistics.h"
#include "audio/encoder/opus_encoder_wrapper.h"
#include "audio/encoder/encoder_worker.h"
#include "audio/processing/audio_frame_queue.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>

namespace tests {

void TestPacketQueueSPSC() {
    using namespace audiostream::audio::encoder;

    PacketQueue queue(5);
    assert(queue.GetCapacity() == 5);
    assert(queue.GetSize() == 0);
    assert(queue.GetAvailableSlots() == 5);
    assert(queue.IsEmpty());

    EncodedPacket pkt;
    pkt.header.protocolVersion = 1;
    pkt.header.timestamp = 1000;
    pkt.header.sequence = 1;
    pkt.payload.resize(64, 0xAB);

    for (int i = 0; i < 5; ++i) {
        pkt.header.sequence = i + 1;
        assert(queue.Push(pkt));
    }

    assert(queue.IsFull());
    assert(queue.GetSize() == 5);
    assert(!queue.Push(pkt)); // Overflow prevented

    EncodedPacket popped;
    assert(queue.Pop(popped));
    assert(popped.header.sequence == 1);
    assert(queue.GetSize() == 4);

    queue.Clear();
    assert(queue.IsEmpty());

    std::cout << "[PASS] PacketQueue: SPSC lock-free push, pop, and capacity logic verified\n";
}

void TestOpusEncoderWrapper() {
    using namespace audiostream::audio;
    using namespace audiostream::audio::encoder;

    OpusEncoderWrapper wrapper(nullptr);
    AudioFormat fmt(48000, 2, 32, SampleFormat::PcmFloat32);
    audiostream::core::EncoderConfig cfg{192000, 20, 10, true};

    assert(wrapper.Initialize(fmt, cfg));
    assert(wrapper.IsInitialized());

    PCMFrame pcmFrame;
    pcmFrame.timestamp = 2000;
    pcmFrame.metadata.timestamp = 2000;
    pcmFrame.metadata.sequence = 42;
    pcmFrame.frame_count = 960;  // 20ms at 48kHz
    pcmFrame.sample_count = 1920; // 960 * 2ch
    pcmFrame.data_size = 1920 * sizeof(float);
    pcmFrame.data.resize(pcmFrame.data_size, 0);

    EncodedPacket outPacket;
    assert(wrapper.EncodeFrame(pcmFrame, outPacket));
    assert(outPacket.header.protocolVersion == 1);
    assert(outPacket.header.timestamp == 2000);
    assert(outPacket.header.sequence == 42);
    assert(!outPacket.payload.empty());

    assert(wrapper.SetBitrate(256000));

    wrapper.Shutdown();
    assert(!wrapper.IsInitialized());

    std::cout << "[PASS] OpusEncoderWrapper: Initialization, frame compression, and bitrate updates verified\n";
}

void TestEncoderWorkerEndToEnd() {
    using namespace audiostream::audio;
    using namespace audiostream::audio::processing;
    using namespace audiostream::audio::encoder;

    auto pcmQueue = std::make_shared<AudioFrameQueue>(10);
    EncoderWorker worker(nullptr);

    AudioFormat fmt(48000, 2, 32, SampleFormat::PcmFloat32);
    audiostream::core::EncoderConfig cfg{192000, 20, 10, true};

    assert(worker.Initialize(fmt, cfg));
    assert(worker.GetState() == EncoderState::Idle);

    assert(worker.Start(pcmQueue));
    assert(worker.GetState() == EncoderState::Running);

    // Push 3 valid PCMFrames into pcmQueue
    PCMFrame frame;
    frame.timestamp = 5000;
    frame.metadata.timestamp = 5000;
    frame.frame_count = 960;
    frame.sample_count = 1920;
    frame.data_size = 1920 * sizeof(float);
    frame.data.resize(frame.data_size, 0x01);

    for (int i = 0; i < 3; ++i) {
        frame.timestamp = 5000 + i * 20;
        frame.metadata.timestamp = frame.timestamp;
        assert(pcmQueue->Push(frame));
    }

    // Wait briefly for worker thread loop
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    auto stats = worker.GetStatistics();
    assert(stats != nullptr);
    assert(stats->GetFramesEncoded() == 3);
    assert(stats->GetPacketsGenerated() == 3);
    assert(stats->GetFramesFailed() == 0);

    auto pktQueue = worker.GetPacketQueue();
    assert(pktQueue != nullptr);
    assert(pktQueue->GetSize() == 3);

    EncodedPacket pkt;
    assert(pktQueue->Pop(pkt));
    assert(pkt.header.sequence == 0); // First packet sequence starts at 0

    worker.Stop();
    assert(worker.GetState() == EncoderState::Idle);

    std::cout << "[PASS] EncoderWorker: End-to-end frame processing from PCM queue to EncodedPacket queue verified\n";
}

} // namespace tests

void RunOpusEncoderTests() {
    std::cout << "\n== Opus Audio Encoder Tests ==\n";
    tests::TestPacketQueueSPSC();
    tests::TestOpusEncoderWrapper();
    tests::TestEncoderWorkerEndToEnd();
    std::cout << "== All Opus Encoder Tests Passed ==\n\n";
}
