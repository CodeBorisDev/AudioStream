cmake_minimum_required(VERSION 3.20)
project(AudioStreamServer VERSION 1.0.0 LANGUAGES CXX)

# Enforce modern C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set minimum policy version to bypass legacy CMake < 3.5 errors in dependencies
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# Fix timestamp warning policy
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# Add options for building tests
option(BUILD_TESTING "Build the unit test suite" ON)

# Configure output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Fetch dependencies before enabling project-wide strict -Werror
include(FetchContent)
FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(json)

# Fetch official Xiph Opus codec library (static build, skip Opus internal tests)
set(_AUDIOSTREAM_BUILD_TESTING ${BUILD_TESTING})
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    opus
    URL https://github.com/xiph/opus/releases/download/v1.5.2/opus-1.5.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(opus)
set(BUILD_TESTING ${_AUDIOSTREAM_BUILD_TESTING} CACHE BOOL "Build the unit test suite" FORCE)

# Compiler warnings and options for project targets
if(MSVC)
    add_compile_options(/W4 /WX /permissive- /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Define Library Targets for Modules

# 1. Utils (STATIC)
add_library(utils STATIC
    src/utils/helpers.cpp
)
target_include_directories(utils PUBLIC include)

# 1.5 Audio (STATIC) — Windows Audio capture engine, device enumeration, WASAPI loopback
add_library(audio STATIC
    src/audio/wasapi/com_initializer.cpp
    src/audio/wasapi/wasapi_helpers.cpp
    src/audio/ring_buffer.cpp
    src/audio/capture_statistics.cpp
    src/audio/device_manager.cpp
    src/audio/capture_session.cpp
    src/audio/audio_engine.cpp
    src/audio/processing/pipeline_statistics.cpp
    src/audio/processing/frame_validator.cpp
    src/audio/processing/audio_clock.cpp
    src/audio/processing/audio_frame_queue.cpp
    src/audio/processing/audio_processor.cpp
    src/audio/processing/audio_pipeline.cpp
    src/audio/encoder/packet_queue.cpp
    src/audio/encoder/encoder_statistics.cpp
    src/audio/encoder/opus_encoder_wrapper.cpp
    src/audio/encoder/encoder_worker.cpp
    src/network/protocol/packet_types.cpp
    src/network/protocol/packet_serializer.cpp
    src/network/protocol/packet_deserializer.cpp
    src/network/udp_socket.cpp
    src/network/client_manager.cpp
    src/network/network_statistics.cpp
    src/network/packet_sender.cpp
    src/network/streaming_manager.cpp
    src/network/tcp_usb_server.cpp
    src/network/usb_device_bridge.cpp
)
target_include_directories(audio PUBLIC include)
target_link_libraries(audio PUBLIC logger utils opus)
if(WIN32)
    target_link_libraries(audio PUBLIC ole32 oleaut32 uuid ws2_32 iphlpapi winmm)
endif()

# 2. Core (STATIC) — application lifecycle, state, diagnostics, timing
add_library(core STATIC
    src/core/clock.cpp
    src/core/performance_timer.cpp
    src/core/state_manager.cpp
    src/core/diagnostics_manager.cpp
    src/core/application_context.cpp
    src/core/core_engine.cpp
)
target_include_directories(core PUBLIC include)
if(WIN32)
    target_link_libraries(core PUBLIC audio psapi)
endif()

# 3. Logger (STATIC)
add_library(logger STATIC
    src/logger/logger.cpp
)
target_include_directories(logger PUBLIC include)
target_link_libraries(logger PUBLIC utils)

# 4. Platform (STATIC)
add_library(platform STATIC
    src/platform/com_initializer.cpp
    src/platform/registry_manager.cpp
)
target_include_directories(platform PUBLIC include)
target_link_libraries(platform PUBLIC utils logger)

# 5. Config (STATIC)
add_library(config STATIC
    src/config/config_manager.cpp
)
target_include_directories(config PUBLIC include)
target_link_libraries(config PUBLIC nlohmann_json::nlohmann_json logger utils core)

# 6. Gui (STATIC)
add_library(gui STATIC
    src/gui/window.cpp
    src/gui/ui_renderer.cpp
    src/gui/settings_dialog.cpp
)
target_include_directories(gui PUBLIC include)
target_link_libraries(gui PUBLIC platform logger config utils core)
if(WIN32)
    target_link_libraries(gui PUBLIC user32 gdi32 shell32 comctl32 d3d11 d2d1 dwrite dxgi dwmapi uxtheme)
endif()

# 7. App (STATIC)
add_library(app STATIC
    src/app/application.cpp
)
target_include_directories(app PUBLIC include)
target_link_libraries(app PUBLIC gui config platform logger utils core)

# Main Executable (WIN32 subsystem — no background terminal window in production)
add_executable(AudioStreamServer WIN32
        src/app/main.cpp
        resources/version.rc
        resources/icons/icon.rc
)
target_link_libraries(AudioStreamServer PRIVATE app)
if(MSVC)
    set_target_properties(AudioStreamServer PROPERTIES LINK_FLAGS "/ENTRY:mainCRTStartup")
endif()

# Subdirectories for testing
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MINGW)
    target_link_options(AudioStreamServer PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
    )
endif()
