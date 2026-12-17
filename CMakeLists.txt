cmake_minimum_required(VERSION 3.22)

project(mux76MidiAssistant VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
endif()

include(CTest)
include(FetchContent)

# Pure C++20 Music Theory & MIDI Harmonic Engine
add_subdirectory(libs/harmonic_core)

# Fetch JUCE 8 for native macOS VST3 plugin build
option(MUX76_BUILD_VST3 "Build mux76 MIDI Assistant VST3 plugin" ON)

if(MUX76_BUILD_VST3)
    set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.18-security
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)

    add_subdirectory(apps/vst3_plugin)
endif()
