#include "platform/registry_manager.h"
#include "logger/logger.h"
#include <windows.h>

namespace audiostream::platform {

RegistryManager::RegistryManager(std::shared_ptr<logger::Logger> logger) : logger_(std::move(logger)) {}

bool RegistryManager::SetAutoStart(bool enable) {
    HKEY hKey;
    LPCWSTR czStartPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, czStartPath, 0, KEY_SET_VALUE, &hKey);
    if (result != ERROR_SUCCESS) {
        if (logger_) {
            logger_->Error("Failed to open Registry Key HKEY_CURRENT_USER\\" + std::to_string(result));
        }
        return false;
    }

    if (enable) {
        wchar_t szPath[MAX_PATH];
        DWORD dwSize = GetModuleFileNameW(nullptr, szPath, MAX_PATH);
        if (dwSize == 0) {
            RegCloseKey(hKey);
            return false;
        }

        // Add quote marks to handle paths containing spaces
        std::wstring quotedPath = L"\"" + std::wstring(szPath) + L"\"";
        
        result = RegSetValueExW(
            hKey, 
            registry_key_name_.c_str(), 
            0, 
            REG_SZ, 
            reinterpret_cast<const BYTE*>(quotedPath.c_str()), 
            static_cast<DWORD>((quotedPath.length() + 1) * sizeof(wchar_t))
        );
        
        RegCloseKey(hKey);
        
        if (result == ERROR_SUCCESS) {
            if (logger_) {
                logger_->Info("Auto-Start enabled in registry successfully.");
            }
            return true;
        } else {
            if (logger_) {
                logger_->Error("Failed to set Registry auto-start value: " + std::to_string(result));
            }
            return false;
        }
    } else {
        result = RegDeleteValueW(hKey, registry_key_name_.c_str());
        RegCloseKey(hKey);
        
        if (result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND) {
            if (logger_) {
                logger_->Info("Auto-Start disabled in registry successfully.");
            }
            return true;
        } else {
            if (logger_) {
                logger_->Error("Failed to delete Registry auto-start value: " + std::to_string(result));
            }
            return false;
        }
    }
}

bool RegistryManager::IsAutoStartEnabled() const {
    HKEY hKey;
    LPCWSTR czStartPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, czStartPath, 0, KEY_QUERY_VALUE, &hKey);
    if (result != ERROR_SUCCESS) {
        return false;
    }

    result = RegQueryValueExW(hKey, registry_key_name_.c_str(), nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(hKey);

    return result == ERROR_SUCCESS;
}

} // namespace audiostream::platform
