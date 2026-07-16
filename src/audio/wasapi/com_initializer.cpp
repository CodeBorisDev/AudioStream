#include "audio/wasapi/com_initializer.h"
#include <objbase.h>

namespace audiostream::audio::wasapi {

ComInitializer::ComInitializer(DWORD initMode) {
    HRESULT hr = CoInitializeEx(nullptr, initMode | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(hr) || hr == S_FALSE) {
        initialized_ = true;
    }
}

ComInitializer::~ComInitializer() {
    if (initialized_) {
        CoUninitialize();
    }
}

} // namespace audiostream::audio::wasapi
