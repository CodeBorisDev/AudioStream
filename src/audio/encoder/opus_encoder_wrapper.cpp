#include "audio/encoder/opus_encoder_wrapper.h"
#include <chrono>
#include <cstring>
#include <algorithm>

namespace audiostream::audio::encoder {

OpusEncoderWrapper::OpusEncoderWrapper(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    encoded_buffer_.resize(4000);
}

OpusEncoderWrapper::~OpusEncoderWrapper() {
    Shutdown();
}

bool OpusEncoderWrapper::Initialize(const AudioFormat& format, const core::EncoderConfig& config) {
    Shutdown();

    active_format_ = format;
    active_config_ = config;
    pcm_accumulator_.clear();

    int sampleRate = format.sample_rate > 0 ? static_cast<int>(format.sample_rate) : 48000;
    int channels   = format.channels > 0 ? static_cast<int>(format.channels) : 2;

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    int error = OPUS_OK;
    encoder_ = opus_encoder_create(sampleRate, channels, OPUS_APPLICATION_AUDIO, &error);
    if (error != OPUS_OK || !encoder_) {
        if (logger_) logger_->Error("[OpusEncoder] Failed to create Opus encoder. Error code: " + std::to_string(error));
        return false;
    }

    opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(config.bitrate));
    opus_encoder_ctl(encoder_, OPUS_SET_COMPLEXITY(config.complexity));
    opus_encoder_ctl(encoder_, OPUS_SET_VBR(config.vbr ? 1 : 0));
#endif

    initialized_ = true;
    if (logger_) {
        logger_->Info("[OpusEncoder] Initialized successfully. Rate: " + std::to_string(sampleRate) + "Hz, Ch: "
                      + std::to_string(channels) + ", Bitrate: " + std::to_string(config.bitrate / 1000) + " kbps");
    }
    return true;
}

bool OpusEncoderWrapper::EncodeFrame(const PCMFrame& pcmFrame, EncodedPacket& outPacket) {
    if (!initialized_) return false;

    if (!pcmFrame.data.empty() && pcmFrame.data_size > 0) {
        pcm_accumulator_.insert(pcm_accumulator_.end(), pcmFrame.data.begin(), pcmFrame.data.begin() + pcmFrame.data_size);
    }

    int sampleRate = active_format_.sample_rate > 0 ? static_cast<int>(active_format_.sample_rate) : 48000;
    int channels   = active_format_.channels > 0 ? static_cast<int>(active_format_.channels) : 2;

    int targetFrameSamples = (sampleRate * 10) / 1000; // 480 samples @ 48kHz (10ms low-latency frame)
    if (targetFrameSamples <= 0) targetFrameSamples = 480;

    size_t targetBytesPerSample = (active_format_.sample_format == SampleFormat::PcmFloat32) ? sizeof(float) : sizeof(int16_t);
    size_t requiredBytes = targetFrameSamples * channels * targetBytesPerSample;

    if (pcm_accumulator_.size() < requiredBytes) {
        return false; // Accumulate until 1 complete 10ms frame is ready
    }

    int frameSize = targetFrameSamples;
    (void)frameSize;
    int bytesWritten = 0;

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        if (active_format_.sample_format == SampleFormat::PcmFloat32) {
            const float* floatPcm = reinterpret_cast<const float*>(pcm_accumulator_.data());
            bytesWritten = opus_encode_float(encoder_, floatPcm, frameSize, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        } else {
            const opus_int16* pcm16 = reinterpret_cast<const opus_int16*>(pcm_accumulator_.data());
            bytesWritten = opus_encode(encoder_, pcm16, frameSize, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        }
    }
#else
    if (active_format_.sample_format == SampleFormat::PcmFloat32) {
        size_t sampleCount = targetFrameSamples * channels;
        const float* floatPcm = reinterpret_cast<const float*>(pcm_accumulator_.data());
        int16_t* pcm16Out = reinterpret_cast<int16_t*>(encoded_buffer_.data());
        for (size_t i = 0; i < sampleCount; ++i) {
            float s = floatPcm[i];
            if (s > 1.0f) s = 1.0f;
            if (s < -1.0f) s = -1.0f;
            pcm16Out[i] = static_cast<int16_t>(s * 32767.0f);
        }
        bytesWritten = static_cast<int>(sampleCount * sizeof(int16_t));
    } else {
        std::memcpy(encoded_buffer_.data(), pcm_accumulator_.data(), requiredBytes);
        bytesWritten = static_cast<int>(requiredBytes);
    }
#endif

    pcm_accumulator_.erase(pcm_accumulator_.begin(), pcm_accumulator_.begin() + requiredBytes);

    if (bytesWritten <= 0) {
        return false;
    }

    outPacket.header.protocolVersion = 1;
    outPacket.header.timestamp       = pcmFrame.metadata.timestamp > 0 ? pcmFrame.metadata.timestamp : pcmFrame.timestamp;
    outPacket.header.sequence        = pcmFrame.metadata.sequence;
    outPacket.header.silent          = pcmFrame.metadata.silent;
    outPacket.payload.assign(encoded_buffer_.begin(), encoded_buffer_.begin() + bytesWritten);

    return true;
}

bool OpusEncoderWrapper::SetBitrate(int bitrateBps) {
    active_config_.bitrate = bitrateBps;
#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(bitrateBps));
    }
#endif
    if (logger_) {
        logger_->Info("[OpusEncoder] Bitrate updated to " + std::to_string(bitrateBps / 1000) + " kbps");
    }
    return true;
}

void OpusEncoderWrapper::Reset() {
    pcm_accumulator_.clear();
#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        opus_encoder_ctl(encoder_, OPUS_RESET_STATE);
    }
#endif
}

void OpusEncoderWrapper::Shutdown() {
    pcm_accumulator_.clear();
    if (!initialized_) return;
#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        opus_encoder_destroy(encoder_);
        encoder_ = nullptr;
    }
#endif
    initialized_ = false;
    if (logger_) {
        logger_->Info("[OpusEncoder] Shutdown complete.");
    }
}

EncoderCapabilities OpusEncoderWrapper::GetCapabilities() const {
    return capabilities_;
}

} // namespace audiostream::audio::encoder
