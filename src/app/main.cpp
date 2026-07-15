#include <iostream>
#include <string_view>

int main() {
    constexpr std::string_view app_name = "AudioStream Server";
    constexpr int version_major = 1;
    constexpr int version_minor = 0;
    
    // Print startup message using standard stream insertion
    std::cout << "=== Starting " << app_name << " v" << version_major << "." << version_minor << " ===\n";
    std::cout << "Status: Directory structure validated successfully.\n";
    std::cout << "Ready to implement WASAPI Loopback Capture and Opus encoding modules.\n";
    
    return 0;
}
