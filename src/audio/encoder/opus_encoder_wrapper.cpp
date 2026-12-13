#include "audio/encoder/opus_encoder_wrapper.h"
#include <chrono>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace audiostream::audio::encoder {

namespace {
bool IsOpusSupportedRate(int rate) {
    return rate == 8000 || rate == 12000 || rate == 16000 || rate == 24000 || rate == 48000;
}

int NormalizeFrameDurationMs(int ms) {
    if (ms == 10 || ms == 20 || ms == 40 || ms == 60) return ms;
    return 20;
}
} // namespace

OpusEncoderWrapper::OpusEncoderWrapper(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
    encoded_buffer_.resize(4000);
}

OpusEncoderWrapper::~OpusEncoderWrapper() {
    Shutdown();
}

bool OpusEncoderWrapper::Initialize(const AudioFormat& format, const core::EncoderConfig& config) {
    Shutdown();

    active_format_     = format;
    active_config_     = config;
    frame_duration_ms_ = NormalizeFrameDurationMs(config.frame_duration_ms);
    pcm_accumulator_.clear();
    last_timestamp_ = 0;
    last_sequence_  = 0;
    last_silent_    = false;

    int inRate     = format.sample_rate > 0 ? static_cast<int>(format.sample_rate) : 48000;
    int inChannels = format.channels > 0 ? static_cast<int>(format.channels) : 2;

    needs_resample_or_downmix_ = !IsOpusSupportedRate(inRate) || (inChannels > 2);
    encoder_sample_rate_       = IsOpusSupportedRate(inRate) ? inRate : 48000;
    encoder_channels_          = (inChannels == 1) ? 1 : 2;
    if (needs_resample_or_downmix_) {
        encoder_sample_rate_ = 48000;
        encoder_channels_    = (inChannels == 1) ? 1 : 2;
    }

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    int error = OPUS_OK;
    encoder_ = opus_encoder_create(encoder_sample_rate_, encoder_channels_, OPUS_APPLICATION_AUDIO, &error);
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
        logger_->Info("[OpusEncoder] Initialized successfully. Rate: " + std::to_string(encoder_sample_rate_) + "Hz, Ch: "
                      + std::to_string(encoder_channels_) + ", Frame: " + std::to_string(frame_duration_ms_)
                      + "ms, Bitrate: " + std::to_string(config.bitrate / 1000) + " kbps");
    }
    return true;
}

void OpusEncoderWrapper::PushInputFrame(const PCMFrame& pcmFrame) {
    if (!initialized_ || pcmFrame.data.empty() || pcmFrame.data_size == 0) return;

    last_timestamp_ = pcmFrame.metadata.timestamp > 0 ? pcmFrame.metadata.timestamp : pcmFrame.timestamp;
    last_sequence_  = pcmFrame.metadata.sequence;
    last_silent_    = pcmFrame.metadata.silent;

    size_t validBytes = std::min<size_t>(pcmFrame.data_size, pcmFrame.data.size());

    if (!needs_resample_or_downmix_) {
        pcm_accumulator_.insert(pcm_accumulator_.end(), pcmFrame.data.begin(), pcmFrame.data.begin() + validBytes);
        return;
    }

    // Convert input to float, downmix to encoder_channels_, and linearly resample to encoder_sample_rate_
    int inRate     = active_format_.sample_rate > 0 ? static_cast<int>(active_format_.sample_rate) : 48000;
    int inChannels = active_format_.channels > 0 ? static_cast<int>(active_format_.channels) : 2;
    size_t bytesPerSample = (active_format_.sample_format == SampleFormat::PcmFloat32) ? sizeof(float) : sizeof(int16_t);
    size_t inFrameBytes   = static_cast<size_t>(inChannels) * bytesPerSample;
    if (inFrameBytes == 0) return;

    size_t inFrames = validBytes / inFrameBytes;
    if (inFrames == 0) return;

    pcm_float_buffer_.resize(inFrames * encoder_channels_);
    for (size_t i = 0; i < inFrames; ++i) {
        if (encoder_channels_ == 1) {
            float sum = 0.0f;
            for (int c = 0; c < inChannels; ++c) {
                size_t idx = i * inChannels + c;
                float s = (active_format_.sample_format == SampleFormat::PcmFloat32)
                    ? reinterpret_cast<const float*>(pcmFrame.data.data())[idx]
                    : static_cast<float>(reinterpret_cast<const int16_t*>(pcmFrame.data.data())[idx]) / 32768.0f;
                sum += s;
            }
            pcm_float_buffer_[i] = sum / static_cast<float>(inChannels);
        } else {
            // Stereo output: take L/R (first two channels) and fold center/surround if >2ch
            float l = 0.0f, r = 0.0f;
            for (int c = 0; c < inChannels; ++c) {
                size_t idx = i * inChannels + c;
                float s = (active_format_.sample_format == SampleFormat::PcmFloat32)
                    ? reinterpret_cast<const float*>(pcmFrame.data.data())[idx]
                    : static_cast<float>(reinterpret_cast<const int16_t*>(pcmFrame.data.data())[idx]) / 32768.0f;
                if (c == 0) l += s;
                else if (c == 1) r += s;
                else if (c == 2) { l += 0.707f * s; r += 0.707f * s; } // Center
                else if (c % 2 == 0) l += 0.5f * s;
                else r += 0.5f * s;
            }
            pcm_float_buffer_[i * 2]     = std::clamp(l, -1.0f, 1.0f);
            pcm_float_buffer_[i * 2 + 1] = std::clamp(r, -1.0f, 1.0f);
        }
    }

    size_t outFrames = (inRate == encoder_sample_rate_)
        ? inFrames
        : static_cast<size_t>(std::llround(static_cast<double>(inFrames) * encoder_sample_rate_ / inRate));
    if (outFrames == 0) return;

    size_t outSamples = outFrames * encoder_channels_;
    std::vector<float> resampled(outSamples);
    if (inRate == encoder_sample_rate_ || inFrames == 1) {
        std::memcpy(resampled.data(), pcm_float_buffer_.data(), outSamples * sizeof(float));
    } else {
        double ratio = static_cast<double>(inFrames - 1) / static_cast<double>(outFrames - 1);
        for (size_t i = 0; i < outFrames; ++i) {
            double pos = i * ratio;
            size_t idx0 = static_cast<size_t>(pos);
            size_t idx1 = std::min(idx0 + 1, inFrames - 1);
            float frac = static_cast<float>(pos - static_cast<double>(idx0));
            for (int c = 0; c < encoder_channels_; ++c) {
                float a = pcm_float_buffer_[idx0 * encoder_channels_ + c];
                float b = pcm_float_buffer_[idx1 * encoder_channels_ + c];
                resampled[i * encoder_channels_ + c] = a + (b - a) * frac;
            }
        }
    }

    // Store normalized floats (or int16 if input format was int16)
    if (active_format_.sample_format == SampleFormat::PcmFloat32) {
        const uint8_t* raw = reinterpret_cast<const uint8_t*>(resampled.data());
        pcm_accumulator_.insert(pcm_accumulator_.end(), raw, raw + resampled.size() * sizeof(float));
    } else {
        size_t oldSize = pcm_accumulator_.size();
        pcm_accumulator_.resize(oldSize + resampled.size() * sizeof(int16_t));
        int16_t* dst = reinterpret_cast<int16_t*>(pcm_accumulator_.data() + oldSize);
        for (size_t i = 0; i < resampled.size(); ++i) {
            dst[i] = static_cast<int16_t>(std::clamp(resampled[i], -1.0f, 1.0f) * 32767.0f);
        }
    }
}

bool OpusEncoderWrapper::EncodeNextPacket(EncodedPacket& outPacket) {
    if (!initialized_) return false;

    int targetFrameSamples = (encoder_sample_rate_ * frame_duration_ms_) / 1000;
    if (targetFrameSamples <= 0) targetFrameSamples = 960;

    size_t targetBytesPerSample = (active_format_.sample_format == SampleFormat::PcmFloat32) ? sizeof(float) : sizeof(int16_t);
    size_t requiredBytes = static_cast<size_t>(targetFrameSamples) * static_cast<size_t>(encoder_channels_) * targetBytesPerSample;

    if (pcm_accumulator_.size() < requiredBytes) {
        return false; // Accumulate until 1 complete frame is ready
    }

    int bytesWritten = 0;

#if __has_include(<opus/opus.h>) || __has_include(<opus.h>)
    if (encoder_) {
        if (active_format_.sample_format == SampleFormat::PcmFloat32) {
            const float* floatPcm = reinterpret_cast<const float*>(pcm_accumulator_.data());
            bytesWritten = opus_encode_float(encoder_, floatPcm, targetFrameSamples, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        } else {
            const opus_int16* pcm16 = reinterpret_cast<const opus_int16*>(pcm_accumulator_.data());
            bytesWritten = opus_encode(encoder_, pcm16, targetFrameSamples, encoded_buffer_.data(), static_cast<opus_int32>(encoded_buffer_.size()));
        }
    }
#else
    if (active_format_.sample_format == SampleFormat::PcmFloat32) {
        size_t sampleCount = static_cast<size_t>(targetFrameSamples) * static_cast<size_t>(encoder_channels_);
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
    outPacket.header.timestamp       = last_timestamp_;
    outPacket.header.sequence        = last_sequence_;
    outPacket.header.silent          = last_silent_;
    outPacket.payload.assign(encoded_buffer_.begin(), encoded_buffer_.begin() + bytesWritten);

    // Advance timestamp monotonically for any additional frames drained from the same PCM chunk
    last_timestamp_ += static_cast<uint64_t>(frame_duration_ms_) * 10000ULL;
    return true;
}

bool OpusEncoderWrapper::EncodeFrame(const PCMFrame& pcmFrame, EncodedPacket& outPacket) {
    if (!initialized_) return false;
    PushInputFrame(pcmFrame);
    return EncodeNextPacket(outPacket);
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
    last_timestamp_ = 0;
    last_sequence_  = 0;
    last_silent_    = false;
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
