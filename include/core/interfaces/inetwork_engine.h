#pragma once

#include <string_view>

namespace audiostream::core {

class INetworkEngine {
public:
    virtual ~INetworkEngine() = default;

    virtual bool Initialize() = 0;
    virtual bool StartServer() = 0;
    virtual void StopServer() = 0;
    virtual void Shutdown() = 0;
    virtual bool IsRunning() const = 0;
    virtual int GetConnectedClientsCount() const = 0;
};

} // namespace audiostream::core
