#pragma once

#include "audio/pcm_frame.h"
#include "audio/audio_format.h"
#include "audio/encoder/encoded_packet.h"
#include "audio/encoder/encoder_capabilities.h"
#include "core/types.h"
#include "logger/logger.h"
#include <memory>
#include <vector>

#if __has_include(<opus/opus.h>)
#include <opus/opus.h>
#elif __has_include(<opus.h>)
#include <opus.h>
#else
// Fallback definitions for Opus C API symbols when compiled without local Opus SDK installed
typedef struct OpusEncoder OpusEncoder;
#define OPUS_OK 0
#define OPUS_APPLICATION_AUDIO 2049
#define OPUS_SET_BITRATE_REQUEST 4002
#define OPUS_SET_COMPLEXITY_REQUEST 4010
#define OPUS_SET_VBR_REQUEST 4006
#define OPUS_AUTO -1000
#endif

namespace audiostream::audio::encoder {

class OpusEncoderWrapper {
public:
    explicit OpusEncoderWrapper(std::shared_ptr<logger::Logger> logger);
    ~OpusEncoderWrapper();

    // Initialize Opus C encoder with format and configuration
    bool Initialize(const AudioFormat& format, const core::EncoderConfig& config);

    // Encode a raw PCMFrame into an EncodedPacket
    bool EncodeFrame(const PCMFrame& pcmFrame, EncodedPacket& outPacket);

    // Dynamically adjust bitrate (in bits per second)
    bool SetBitrate(int bitrateBps);

    // Reset encoder internal state
    void Reset();

    // Destroy and release OpusEncoder memory
    void Shutdown();

    // Get encoder capabilities
    EncoderCapabilities GetCapabilities() const;

    // Check if initialized
    bool IsInitialized() const { return initialized_; }

private:
    std::shared_ptr<logger::Logger> logger_;
    OpusEncoder*                    encoder_{nullptr};
    AudioFormat                     active_format_;
    core::EncoderConfig             active_config_;
    EncoderCapabilities             capabilities_;
    std::vector<float>              pcm_float_buffer_;
    std::vector<uint8_t>            encoded_buffer_;
    std::vector<uint8_t>            pcm_accumulator_;
    bool                            initialized_{false};
};

} // namespace audiostream::audio::encoder
