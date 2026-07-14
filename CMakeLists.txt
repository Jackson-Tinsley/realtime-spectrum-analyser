cmake_minimum_required(VERSION 3.24)

if(POLICY CMP0219)
    cmake_policy(SET CMP0219 NEW)
endif()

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
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
set(CMAKE_POLICY_DEFAULT_CMP0219 NEW)
FetchContent_MakeAvailable(SDL3)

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

add_library(spectrum_display
    src/display/sdl_spectrum_view.cpp
)
target_include_directories(spectrum_display PUBLIC include PRIVATE src)
target_link_libraries(spectrum_display PUBLIC spectrum_core SDL3::SDL3)

add_library(spectrum_app
    src/app/application.cpp
)
target_include_directories(spectrum_app PUBLIC include PRIVATE src)
target_link_libraries(spectrum_app PUBLIC spectrum_core)

add_executable(realtime-spectrum-analyser src/main.cpp)
target_include_directories(realtime-spectrum-analyser PRIVATE include src)
target_link_libraries(realtime-spectrum-analyser PRIVATE
    spectrum_app
    spectrum_display
    spectrum_core
    miniaudio
)

install(TARGETS realtime-spectrum-analyser RUNTIME DESTINATION .)
install(FILES README.md CHANGELOG.md LICENSE THIRD_PARTY_NOTICES.md DESTINATION .)

if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
set(CPACK_PACKAGE_NAME "realtime-spectrum-analyser")
set(CPACK_PACKAGE_VENDOR "Jackson Steele Tinsley")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(SPECTRUM_PACKAGE_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}" CACHE STRING
    "Architecture label used in release archive names"
)
set(CPACK_PACKAGE_FILE_NAME
    "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${SPECTRUM_PACKAGE_ARCHITECTURE}"
)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
include(CPack)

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
    add_test(
        NAME portable_math_thread_api_test
        COMMAND ${CMAKE_COMMAND}
                -DSOURCE_FILES=${CMAKE_CURRENT_SOURCE_DIR}/include/spectrum/math_worker.hpp|${CMAKE_CURRENT_SOURCE_DIR}/src/pipeline/math_worker.cpp
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/portable_thread_api_test.cmake
    )

    add_executable(frequency_mapper_test tests/frequency_mapper_test.cpp)
    target_link_libraries(frequency_mapper_test PRIVATE spectrum_core)
    add_test(NAME frequency_mapper_test COMMAND frequency_mapper_test)

    add_executable(wav_source_test tests/wav_source_test.cpp)
    target_link_libraries(wav_source_test PRIVATE spectrum_core miniaudio)
    target_include_directories(wav_source_test PRIVATE src)
    add_test(NAME wav_source_test COMMAND wav_source_test)
    add_test(
        NAME portable_wav_thread_api_test
        COMMAND ${CMAKE_COMMAND}
                -DSOURCE_FILES=${CMAKE_CURRENT_SOURCE_DIR}/src/platform/wav_source.hpp|${CMAKE_CURRENT_SOURCE_DIR}/src/platform/wav_source.cpp
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/portable_thread_api_test.cmake
    )

    add_executable(sdl_view_smoke_test tests/sdl_view_smoke_test.cpp)
    target_include_directories(sdl_view_smoke_test PRIVATE include src)
    target_link_libraries(sdl_view_smoke_test PRIVATE spectrum_display)
    add_test(NAME display_smoke_test COMMAND sdl_view_smoke_test)
    set_tests_properties(display_smoke_test PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

    add_executable(application_test tests/application_test.cpp)
    target_include_directories(application_test PRIVATE include src)
    target_link_libraries(application_test PRIVATE spectrum_app)
    add_test(NAME application_test COMMAND application_test)

    add_test(
        NAME package_layout_test
        COMMAND ${CMAKE_COMMAND}
                -DBUILD_DIR=${CMAKE_BINARY_DIR}
                -DINSTALL_DIR=${CMAKE_BINARY_DIR}/package-layout
                -DEXECUTABLE_NAME=realtime-spectrum-analyser${CMAKE_EXECUTABLE_SUFFIX}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/package_layout_test.cmake
    )

    add_test(
        NAME ci_workflow_test
        COMMAND ${CMAKE_COMMAND}
                -DWORKFLOW_FILE=${CMAKE_CURRENT_SOURCE_DIR}/.github/workflows/build.yml
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ci_workflow_test.cmake
    )
endif()
