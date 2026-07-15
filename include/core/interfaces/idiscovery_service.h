#pragma once

namespace audiostream::core {

class IDiscoveryService {
public:
    virtual ~IDiscoveryService() = default;

    virtual bool Initialize() = 0;
    virtual bool StartAdvertising() = 0;
    virtual void StopAdvertising() = 0;
    virtual void Shutdown() = 0;
    virtual bool IsAdvertising() const = 0;
};

} // namespace audiostream::core
