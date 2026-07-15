#pragma once

#include <memory>

namespace audiostream::logger { class Logger; }

namespace audiostream::platform {

class ComInitializer {
public:
    explicit ComInitializer(std::shared_ptr<logger::Logger> logger);
    ~ComInitializer();

    // Disable copy
    ComInitializer(const ComInitializer&) = delete;
    ComInitializer& operator=(const ComInitializer&) = delete;

    bool IsInitialized() const { return initialized_; }

private:
    std::shared_ptr<logger::Logger> logger_;
    bool initialized_ = false;
};

} // namespace audiostream::platform
