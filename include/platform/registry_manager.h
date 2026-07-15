#pragma once

#include <memory>
#include <string>

namespace audiostream::logger { class Logger; }

namespace audiostream::platform {

class RegistryManager {
public:
    explicit RegistryManager(std::shared_ptr<logger::Logger> logger);
    ~RegistryManager() = default;

    // Set whether application should autostart on Windows boot
    bool SetAutoStart(bool enable);
    bool IsAutoStartEnabled() const;

private:
    std::shared_ptr<logger::Logger> logger_;
    std::wstring registry_key_name_ = L"AudioStreamServer";
};

} // namespace audiostream::platform
