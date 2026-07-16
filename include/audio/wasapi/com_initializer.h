#pragma once

#include <windows.h>

namespace audiostream::audio::wasapi {

class ComInitializer {
public:
    explicit ComInitializer(DWORD initMode = COINIT_MULTITHREADED);
    ~ComInitializer();

    ComInitializer(const ComInitializer&) = delete;
    ComInitializer& operator=(const ComInitializer&) = delete;

    bool IsInitialized() const { return initialized_; }

private:
    bool initialized_ = false;
};

} // namespace audiostream::audio::wasapi
