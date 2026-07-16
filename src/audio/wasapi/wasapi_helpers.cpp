#include "audio/wasapi/wasapi_helpers.h"
#include <audioclient.h>
#include <sstream>
#include <iomanip>

namespace audiostream::audio::wasapi {

std::string GetHResultString(HRESULT hr) {
    switch (hr) {
        case S_OK:
            return "S_OK (Success)";
        case S_FALSE:
            return "S_FALSE (Success with no-op)";
        case E_INVALIDARG:
            return "E_INVALIDARG (Invalid argument)";
        case E_POINTER:
            return "E_POINTER (Null pointer dereference)";
        case E_OUTOFMEMORY:
            return "E_OUTOFMEMORY (Out of memory)";
        case E_NOINTERFACE:
            return "E_NOINTERFACE (Interface not supported)";
        case AUDCLNT_E_ALREADY_INITIALIZED:
            return "AUDCLNT_E_ALREADY_INITIALIZED (Audio client already initialized)";
        case AUDCLNT_E_NOT_INITIALIZED:
            return "AUDCLNT_E_NOT_INITIALIZED (Audio client not initialized)";
        case AUDCLNT_E_UNSUPPORTED_FORMAT:
            return "AUDCLNT_E_UNSUPPORTED_FORMAT (Unsupported audio format)";
        case AUDCLNT_E_DEVICE_IN_USE:
            return "AUDCLNT_E_DEVICE_IN_USE (Audio endpoint device is already in exclusive use)";
        case AUDCLNT_E_DEVICE_INVALIDATED:
            return "AUDCLNT_E_DEVICE_INVALIDATED (Audio endpoint device has been invalidated/disconnected)";
        case AUDCLNT_E_RESOURCES_INVALIDATED:
            return "AUDCLNT_E_RESOURCES_INVALIDATED (Audio endpoint resources have been invalidated)";
        case AUDCLNT_E_SERVICE_NOT_RUNNING:
            return "AUDCLNT_E_SERVICE_NOT_RUNNING (Windows audio service is not running)";
        case AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED:
            return "AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED (Audio client buffer size is not aligned)";
        case AUDCLNT_E_CPUUSAGE_EXCEEDED:
            return "AUDCLNT_E_CPUUSAGE_EXCEEDED (CPU usage limit exceeded)";
        default: {
            std::ostringstream ss;
            ss << "HRESULT Error Code: 0x" << std::uppercase << std::setw(8) << std::setfill('0') << std::hex << hr;
            return ss.str();
        }
    }
}

} // namespace audiostream::audio::wasapi
