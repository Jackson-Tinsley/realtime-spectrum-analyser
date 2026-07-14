# Copyright (C) 2026 Jackson Steele Tinsley
# SPDX-License-Identifier: GPL-3.0-or-later

if(NOT DEFINED BUILD_DIR OR NOT DEFINED INSTALL_DIR OR NOT DEFINED EXECUTABLE_NAME)
    message(FATAL_ERROR "BUILD_DIR, INSTALL_DIR, and EXECUTABLE_NAME are required")
endif()

file(REMOVE_RECURSE "${INSTALL_DIR}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${INSTALL_DIR}" --config Release
    RESULT_VARIABLE install_result
)
if(NOT install_result EQUAL 0)
    message(FATAL_ERROR "cmake --install failed with exit code ${install_result}")
endif()

foreach(required_file IN ITEMS
    "${EXECUTABLE_NAME}"
    README.md
    CHANGELOG.md
    LICENSE
    THIRD_PARTY_NOTICES.md
)
    if(NOT EXISTS "${INSTALL_DIR}/${required_file}")
        message(FATAL_ERROR "package is missing ${required_file}")
    endif()
endforeach()
