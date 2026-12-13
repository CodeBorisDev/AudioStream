#include "audio/encoder/encoder_worker.h"
#include <chrono>

namespace audiostream::audio::encoder {

std::string EncoderStateToString(EncoderState state) {
    switch (state) {
        case EncoderState::Idle:         return "Idle";
        case EncoderState::Initializing: return "Initializing";
        case EncoderState::Starting:     return "Starting";
        case EncoderState::Running:      return "Running";
        case EncoderState::Stopping:     return "Stopping";
        case EncoderState::Error:        return "Error";
        default:                         return "Unknown";
    }
}

EncoderWorker::EncoderWorker(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    stats_           = std::make_shared<EncoderStatistics>();
    packet_queue_    = std::make_shared<PacketQueue>(250);
    encoder_wrapper_ = std::make_unique<OpusEncoderWrapper>(logger_);
}

EncoderWorker::~EncoderWorker() {
    Shutdown();
}

bool EncoderWorker::Initialize(const AudioFormat& format, const core::EncoderConfig& config) {
    state_.store(EncoderState::Initializing);
    active_format_ = format;
    active_config_ = config;

    if (!encoder_wrapper_->Initialize(format, config)) {
        state_.store(EncoderState::Error);
        if (logger_) logger_->Error("[EncoderWorker] Failed to initialize OpusEncoderWrapper.");
        return false;
    }

    if (stats_) {
        stats_->SetCurrentBitrate(config.bitrate);
    }

    state_.store(EncoderState::Idle);
    if (logger_) {
        logger_->Info("[EncoderWorker] Initialized. Target bitrate: " + std::to_string(config.bitrate / 1000) + " kbps.");
    }
    return true;
}

bool EncoderWorker::Start(std::shared_ptr<processing::AudioFrameQueue> pcmQueue) {
    if (running_.load()) {
        if (logger_) logger_->Warn("[EncoderWorker] Already running.");
        return true;
    }

    if (!pcmQueue) {
        if (logger_) logger_->Error("[EncoderWorker] Cannot start: Invalid AudioFrameQueue.");
        state_.store(EncoderState::Error);
        return false;
    }

    state_.store(EncoderState::Starting);
    running_.store(true);
    active_pcm_queue_ = pcmQueue;
    packet_sequence_ = 0;

    if (stats_) stats_->Reset();
    if (encoder_wrapper_) encoder_wrapper_->Reset();

    try {
        worker_thread_ = std::thread(&EncoderWorker::WorkerThreadLoop, this, pcmQueue);
        state_.store(EncoderState::Running);
        if (logger_) logger_->Info("[EncoderWorker] Encoding worker thread started successfully.");
        return true;
    } catch (const std::exception& ex) {
        running_.store(false);
        state_.store(EncoderState::Error);
        if (logger_) logger_->Error(std::string("[EncoderWorker] Failed to spawn encoding worker thread: ") + ex.what());
        return false;
    }
}

void EncoderWorker::Stop() {
    if (!running_.load()) return;

    state_.store(EncoderState::Stopping);
    running_.store(false);
    if (active_pcm_queue_) active_pcm_queue_->Wake();

    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
    active_pcm_queue_.reset();

    state_.store(EncoderState::Idle);
    if (logger_) logger_->Info("[EncoderWorker] Encoding worker thread stopped cleanly.");
}

void EncoderWorker::Shutdown() {
    Stop();
    if (encoder_wrapper_) {
        encoder_wrapper_->Shutdown();
    }
}

bool EncoderWorker::SetBitrate(int bitrateBps) {
    active_config_.bitrate = bitrateBps;
    if (stats_) stats_->SetCurrentBitrate(bitrateBps);
    if (encoder_wrapper_) return encoder_wrapper_->SetBitrate(bitrateBps);
    return false;
}

EncoderState EncoderWorker::GetState() const {
    return state_.load(std::memory_order_relaxed);
}

std::shared_ptr<EncoderStatistics> EncoderWorker::GetStatistics() const {
    return stats_;
}

std::shared_ptr<PacketQueue> EncoderWorker::GetPacketQueue() const {
    return packet_queue_;
}

void EncoderWorker::WorkerThreadLoop(std::shared_ptr<processing::AudioFrameQueue> pcmQueue) {
    PCMFrame      pcmFrame;
    EncodedPacket packet;

    while (running_.load(std::memory_order_relaxed)) {
        if (pcmQueue->Pop(pcmFrame)) {
            encoder_wrapper_->PushInputFrame(pcmFrame);

            // Drain all complete Opus frames accumulated from this PCM chunk
            bool producedAny = false;
            while (running_.load(std::memory_order_relaxed)) {
                auto startTime = std::chrono::steady_clock::now();
                if (!encoder_wrapper_->EncodeNextPacket(packet)) {
                    break;
                }
                producedAny = true;

                // Assign wrapping 32-bit sequence number
                packet.header.sequence = packet_sequence_++;

                bool queued = packet_queue_->Push(packet);

                auto endTime = std::chrono::steady_clock::now();
                std::chrono::duration<double, std::micro> elapsedUs = endTime - startTime;

                if (stats_) {
                    if (queued) {
                        stats_->IncrementFramesEncoded();
                        stats_->IncrementPacketsGenerated();
                        stats_->SetEncodeTimeUs(elapsedUs.count());
                        stats_->SetQueueMetrics(packet_queue_->GetSize(), packet_queue_->GetCapacity());
                    } else {
                        stats_->IncrementFramesFailed(); // Packet queue full
                    }
                }
            }
            (void)producedAny;
        } else {
            // Block briefly until AudioFrameQueue receives new frames or Stop() wakes us
            pcmQueue->WaitForData(std::chrono::milliseconds(5));
        }
    }
}

} // namespace audiostream::audio::encoder
