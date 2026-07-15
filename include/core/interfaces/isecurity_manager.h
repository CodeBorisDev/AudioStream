#pragma once

#include <vector>
#include <span>

namespace audiostream::core {

class ISecurityManager {
public:
    virtual ~ISecurityManager() = default;

    virtual bool Initialize() = 0;
    virtual std::vector<uint8_t> Encrypt(std::span<const uint8_t> plaintext) = 0;
    virtual std::vector<uint8_t> Decrypt(std::span<const uint8_t> ciphertext) = 0;
    virtual void Shutdown() = 0;
};

} // namespace audiostream::core
