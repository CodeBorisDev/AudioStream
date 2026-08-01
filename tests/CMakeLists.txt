# CMakeLists.txt for the test suite
cmake_minimum_required(VERSION 3.20)
project(AudioStreamServerTests LANGUAGES CXX)

# Build a separate executable for testing
add_executable(AudioStreamServerTests
    test_main.cpp
    test_audio.cpp
    test_audio_pipeline.cpp
    test_opus_encoder.cpp
    test_network.cpp
    test_core.cpp
)

# Reference parent headers
target_include_directories(AudioStreamServerTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

# Link parent modules directly for isolation testing
target_link_libraries(AudioStreamServerTests PRIVATE
    app
)

add_test(NAME AllTests COMMAND AudioStreamServerTests)

# Simple Standalone Test
add_executable(SimpleTest
    simple_test.cpp
)
target_include_directories(SimpleTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)
target_link_libraries(SimpleTest PRIVATE
    audio logger utils
)
