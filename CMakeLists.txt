cmake_minimum_required(VERSION 3.20)
project(AudioStreamServer VERSION 1.0.0 LANGUAGES CXX)

# Enforce modern C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Add options for building UI and tests
option(BUILD_TESTING "Build the unit test suite" ON)
option(BUILD_GUI "Build the graphical user interface" ON)

# Configure output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Include modules
include(GNUInstallDirs)

# Define Compiler Warnings
if(MSVC)
    add_compile_options(/W4 /WX /permissive- /EHsc)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Find Third-Party Dependencies (Placeholder templates)
# find_package(Opus REQUIRED)
# find_package(OpenSSL REQUIRED)

# Primary Server Target
add_executable(AudioStreamServer)

# Source files (to be added incrementally per module)
target_sources(AudioStreamServer PRIVATE
    src/app/main.cpp
)

# Header include paths (Separated public and implementation)
target_include_directories(AudioStreamServer 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Target compile definitions
target_compile_definitions(AudioStreamServer PRIVATE
    _UNICODE
    UNICODE
    WIN32_LEAN_AND_MEAN
)

# Subdirectories for testing
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
