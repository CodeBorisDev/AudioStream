#pragma once

#include <vector>
#include <span>

namespace audiostream::core {

class IEncoder {
public:
    virtual ~IEncoder() = default;

    virtual bool Initialize() = 0;
    virtual std::vector<uint8_t> Encode(std::span<const float> pcmData) = 0;
    virtual void Shutdown() = 0;
};

} // namespace audiostream::core
