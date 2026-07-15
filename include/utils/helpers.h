#pragma once

#include <string>
#include <string_view>

namespace audiostream::utils {

// Time Utilities
std::string GetCurrentDateString(); // YYYY-MM-DD
std::string GetCurrentTimeString(); // HH:MM:SS.mmm

// String Utilities
std::wstring ToWideString(std::string_view str);
std::string ToNarrowString(std::wstring_view wstr);

// File Utilities
bool DirectoryExists(std::string_view path);
bool CreateDirectoryRecursive(std::string_view path);
bool FileExists(std::string_view path);

} // namespace audiostream::utils
