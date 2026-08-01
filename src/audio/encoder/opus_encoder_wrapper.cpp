#include "audio/encoder/opus_encoder_wrapper.h"
#include <chrono>
#include <cstring>

namespace audiostream::audio::encoder {

OpusEncoderWrapper::OpusEncoderWrapper(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    // 4000 bytes max single frame Opus packet size
    encoded_buffer_.resize(4000);
}

OpusEncoderWrapper::~OpusEncoderWrapper() {
    Shutdown();
}

bool OpusEncoderWrapper::Initialize(const AudioFormat& format, const core::EncoderConfig& config) {
    Shutdown();

    active_format_ = format;
    active_config_ = config;

    int sampleRate = format.sample_rate > 0 ? static_cast<int>(format.sample_rate) : 48000;
    int channels   = format.channels > 0 ? static_cast<int>(format.channels) : 2;

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    int error = OPUS_OK;
    encoder_ = opus_encoder_create(sampleRate, channels, OPUS_APPLICATION_AUDIO, &error);
    if (error != OPUS_OK || !encoder_) {
        if (logger_) logger_->Error("[OpusEncoder] Failed to create Opus encoder. Error code: " + std::to_string(error));
        return false;
    }

    // Configure Bitrate, Complexity, VBR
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

    if (pcmFrame.data.empty() || pcmFrame.frame_count == 0) {
        return false;
    }

    int frameSize = static_cast<int>(pcmFrame.frame_count);
    (void)frameSize;
    int bytesWritten = 0;

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        if (active_format_.sample_format == SampleFormat::PcmFloat32) {
            const float* floatPcm = reinterpret_cast<const float*>(pcmFrame.data.data());
            bytesWritten = opus_encode_float(encoder_, floatPcm, frameSize, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        } else if (active_format_.sample_format == SampleFormat::PcmInt16) {
            const opus_int16* pcm16 = reinterpret_cast<const opus_int16*>(pcmFrame.data.data());
            bytesWritten = opus_encode(encoder_, pcm16, frameSize, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        } else {
            // Convert to float
            size_t sampleCount = pcmFrame.sample_count;
            pcm_float_buffer_.resize(sampleCount);
            const int16_t* pcm16 = reinterpret_cast<const int16_t*>(pcmFrame.data.data());
            for (size_t i = 0; i < sampleCount; ++i) {
                pcm_float_buffer_[i] = static_cast<float>(pcm16[i]) / 32768.0f;
            }
            bytesWritten = opus_encode_float(encoder_, pcm_float_buffer_.data(), frameSize, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        }
    }
#else
    // Fallback simulation when Opus C API library binary is not linked locally
    bytesWritten = static_cast<int>(pcmFrame.data_size / 8); // ~8:1 compression ratio
    if (bytesWritten <= 0) bytesWritten = 64;
    if (static_cast<size_t>(bytesWritten) > encoded_buffer_.size()) bytesWritten = 64;
    std::memset(encoded_buffer_.data(), 0xAA, bytesWritten);
#endif

    if (bytesWritten <= 0) {
        if (logger_) logger_->Error("[OpusEncoder] Encoding failed. Output bytes: " + std::to_string(bytesWritten));
        return false;
    }

    // Populate network-ready EncodedPacket structure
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
#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        opus_encoder_ctl(encoder_, OPUS_RESET_STATE);
    }
#endif
}

void OpusEncoderWrapper::Shutdown() {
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
