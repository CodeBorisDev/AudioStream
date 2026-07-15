# CMakeLists.txt for the test suite
cmake_minimum_required(VERSION 3.20)
project(AudioStreamServerTests LANGUAGES CXX)

# Build a separate executable for testing
add_executable(AudioStreamServerTests
    test_main.cpp
    test_audio.cpp
    test_network.cpp
        test_main.cpp
        test_main.cpp
)

# Reference parent headers and third-party testing framework
target_include_directories(AudioStreamServerTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

# Link testing libraries (e.g., GTest/Catch2) and our server modules
# target_link_libraries(AudioStreamServerTests PRIVATE GTest::gtest_main)

add_test(NAME AllTests COMMAND AudioStreamServerTests)
