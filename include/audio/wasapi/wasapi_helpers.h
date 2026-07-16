#pragma once

#include <string>
#include <windows.h>

namespace audiostream::audio::wasapi {

// Convert standard HRESULT and WASAPI specific codes into a readable string
std::string GetHResultString(HRESULT hr);

} // namespace audiostream::audio::wasapi
