#include "utils/helpers.h"
#include <windows.h>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace audiostream::utils {

// Time Utilities
std::string GetCurrentDateString() {
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::tm bt{};
    localtime_s(&bt, &in_time_t);
    
    std::stringstream ss;
    ss << std::put_time(&bt, "%Y-%m-%d");
    return ss.str();
}

std::string GetCurrentTimeString() {
    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch() % std::chrono::seconds(1)
    ).count();
    
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::tm bt{};
    localtime_s(&bt, &in_time_t);
    
    std::stringstream ss;
    ss << std::put_time(&bt, "%H:%M:%S") << "." << std::setfill('0') << std::setw(3) << ms;
    return ss.str();
}

// String Utilities
std::wstring ToWideString(std::string_view str) {
    if (str.empty()) return {};
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), &wstr[0], size_needed);
    return wstr;
}

std::string ToNarrowString(std::wstring_view wstr) {
    if (wstr.empty()) return {};
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
    std::string str(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), &str[0], size_needed, nullptr, nullptr);
    return str;
}

// File Utilities
bool DirectoryExists(std::string_view path) {
    std::filesystem::path p(path);
    return std::filesystem::exists(p) && std::filesystem::is_directory(p);
}

bool CreateDirectoryRecursive(std::string_view path) {
    std::filesystem::path p(path);
    if (std::filesystem::exists(p)) return true;
    return std::filesystem::create_directories(p);
}

bool FileExists(std::string_view path) {
    std::filesystem::path p(path);
    return std::filesystem::exists(p) && std::filesystem::is_regular_file(p);
}

} // namespace audiostream::utils
