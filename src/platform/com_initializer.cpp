#include "platform/com_initializer.h"
#include "logger/logger.h"
#include <windows.h>
#include <objbase.h>

namespace audiostream::platform {

ComInitializer::ComInitializer(std::shared_ptr<logger::Logger> logger) : logger_(std::move(logger)) {
    // Initialize COM Library for the current thread
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(hr)) {
        initialized_ = true;
        if (logger_) {
            logger_->Info("COM Library initialized successfully.");
        }
    } else if (hr == S_FALSE) {
        // COM was already initialized on this thread
        initialized_ = true;
        if (logger_) {
            logger_->Warn("COM Library was already initialized on this thread.");
        }
    } else {
        initialized_ = false;
        if (logger_) {
            logger_->Error("COM Library failed to initialize. HRESULT: " + std::to_string(hr));
        }
    }
}

ComInitializer::~ComInitializer() {
    if (initialized_) {
        CoUninitialize();
        if (logger_) {
            logger_->Info("COM Library uninitialized.");
        }
    }
}

} // namespace audiostream::platform
