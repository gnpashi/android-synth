cmake_minimum_required(VERSION 3.22.1)
project(morphwave LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(oboe REQUIRED CONFIG)

add_library(morphwave SHARED
        jni/JniBridge.cpp
        engine/SynthEngine.cpp
        engine/SynthCore.cpp
        dsp/Fft.cpp
        dsp/Wavetable.cpp
        midi/MidiReader.cpp
)

target_include_directories(morphwave PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# DSP code must be optimised even in debug builds, otherwise the audio callback glitches.
target_compile_options(morphwave PRIVATE -O3 -ffast-math -fno-finite-math-only -Wall -Wextra -Wno-unused-parameter)

target_link_libraries(morphwave PRIVATE oboe::oboe amidi android log)
