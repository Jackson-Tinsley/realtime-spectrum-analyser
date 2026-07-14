# Copyright (C) 2026 Jackson Steele Tinsley
# SPDX-License-Identifier: GPL-3.0-or-later

if(NOT DEFINED WORKFLOW_FILE)
    message(FATAL_ERROR "WORKFLOW_FILE is required")
endif()
if(NOT EXISTS "${WORKFLOW_FILE}")
    message(FATAL_ERROR "CI workflow does not exist: ${WORKFLOW_FILE}")
endif()

file(READ "${WORKFLOW_FILE}" workflow)
foreach(required_text IN ITEMS
    "ubuntu-22.04"
    "macos-latest"
    "macos-universal"
    "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
    "-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0"
    "-DSPECTRUM_PACKAGE_ARCHITECTURE=universal"
    "windows-latest"
    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"
    "actions/checkout@v7"
    "cmake --build build --config Release --parallel"
    "ctest --test-dir build -C Release --output-on-failure"
    "cpack --config build/CPackConfig.cmake -C Release -B dist"
    "actions/upload-artifact@v7"
    "if: runner.os != 'Windows'"
    "archive: false"
)
    string(FIND "${workflow}" "${required_text}" match_position)
    if(match_position EQUAL -1)
        message(FATAL_ERROR "CI workflow is missing: ${required_text}")
    endif()
endforeach()
