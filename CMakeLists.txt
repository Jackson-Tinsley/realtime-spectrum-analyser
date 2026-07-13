cmake_minimum_required(VERSION 3.24)

project(realtime_spectrum_analyser VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(cmake/Dependencies.cmake)
set(MINIAUDIO_NO_EXTRA_NODES ON CACHE BOOL "" FORCE)
set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "" FORCE)
set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "" FORCE)
set(MINIAUDIO_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(miniaudio)

add_library(spectrum_core
    src/app/config.cpp
    src/audio/pcm_converter.cpp
    src/dsp/blackman_harris.cpp
    src/dsp/radix2_fft.cpp
    src/dsp/spectrum_analyser.cpp
    src/display/frequency_mapper.cpp
    src/pipeline/math_worker.cpp
    src/platform/miniaudio_context.cpp
    src/platform/capture_source.cpp
    src/platform/wav_source.cpp
)
target_include_directories(spectrum_core PUBLIC include)
target_include_directories(spectrum_core PRIVATE src)
target_link_libraries(spectrum_core PRIVATE miniaudio)

if(BUILD_TESTING)
    add_executable(config_test tests/config_test.cpp)
    target_link_libraries(config_test PRIVATE spectrum_core)
    add_test(NAME config_test COMMAND config_test)

    add_executable(pcm_converter_test tests/pcm_converter_test.cpp)
    target_link_libraries(pcm_converter_test PRIVATE spectrum_core)
    add_test(NAME pcm_converter_test COMMAND pcm_converter_test)

    add_executable(window_test tests/window_test.cpp)
    target_link_libraries(window_test PRIVATE spectrum_core)
    add_test(NAME window_test COMMAND window_test)

    add_executable(fft_test tests/fft_test.cpp)
    target_link_libraries(fft_test PRIVATE spectrum_core)
    add_test(NAME fft_test COMMAND fft_test)

    add_executable(spectrum_analyser_test tests/spectrum_analyser_test.cpp)
    target_link_libraries(spectrum_analyser_test PRIVATE spectrum_core)
    add_test(NAME spectrum_analyser_test COMMAND spectrum_analyser_test)

    add_executable(pipeline_test tests/pipeline_test.cpp)
    target_link_libraries(pipeline_test PRIVATE spectrum_core)
    add_test(NAME pipeline_test COMMAND pipeline_test)

    add_executable(frequency_mapper_test tests/frequency_mapper_test.cpp)
    target_link_libraries(frequency_mapper_test PRIVATE spectrum_core)
    add_test(NAME frequency_mapper_test COMMAND frequency_mapper_test)

    add_executable(wav_source_test tests/wav_source_test.cpp)
    target_link_libraries(wav_source_test PRIVATE spectrum_core miniaudio)
    target_include_directories(wav_source_test PRIVATE src)
    add_test(NAME wav_source_test COMMAND wav_source_test)
endif()
