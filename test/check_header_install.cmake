# Copyright © 2026 SculkCatalystMC. All rights reserved.
#
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
# distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
#
# SPDX-License-Identifier: MPL-2.0

set(headers_dir "${SOURCE_DIR}/include/sculk/reflection")
file(GLOB_RECURSE headers RELATIVE "${headers_dir}" "${headers_dir}/*.hpp")

foreach(header IN LISTS headers)
    file(STRINGS "${headers_dir}/${header}" includes
        REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]sculk/reflection/(json|jsonc|yaml|toml|properties)/")

    foreach(include IN LISTS includes)
        string(REGEX REPLACE ".*sculk/reflection/(json|jsonc|yaml|toml|properties)/.*" "\\1" dependency "${include}")

        if(NOT header MATCHES "^${dependency}/")
            message(FATAL_ERROR "${header} depends on the ${dependency} format: ${include}")
        endif()
    endforeach()
endforeach()

if(IS_ABSOLUTE "${INSTALL_INCLUDEDIR}" OR INSTALL_INCLUDEDIR MATCHES "(^|[/\\\\])\\.\\.([/\\\\]|$)")
    message(STATUS "Skipping installation check for an include directory outside the temporary prefix")
    return()
endif()

string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef suffix)
set(prefix "${BUILD_DIR}/reflection-install-check-${suffix}")
set(install_command "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${prefix}" --component reflection-headers)

if(NOT CONFIG STREQUAL "")
    list(APPEND install_command --config "${CONFIG}")
endif()

execute_process(COMMAND ${install_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(NOT result STREQUAL "0")
    file(REMOVE_RECURSE "${prefix}")
    message(FATAL_ERROR "Installation failed:\n${output}\n${error}")
endif()

set(installed_headers "${prefix}/${INSTALL_INCLUDEDIR}/sculk/reflection")
set(failure "")

if(NOT EXISTS "${installed_headers}/detail/aggregate.hpp")
    string(APPEND failure "Core headers were not installed.\n")
endif()

if(NOT EXISTS "${installed_headers}/result.hpp")
    string(APPEND failure "The public result header was not installed.\n")
endif()

if(NOT EXISTS "${installed_headers}/properties/reflection.hpp")
    string(APPEND failure "Properties headers were not installed.\n")
endif()

foreach(format IN ITEMS JSON JSONC YAML TOML)
    string(TOLOWER "${format}" directory)

    if(ENABLE_${format} AND NOT EXISTS "${installed_headers}/${directory}/reflection.hpp")
        string(APPEND failure "${format} is enabled but its headers were not installed.\n")
    elseif(NOT ENABLE_${format} AND EXISTS "${installed_headers}/${directory}")
        string(APPEND failure "${format} is disabled but its headers were installed.\n")
    endif()
endforeach()

file(REMOVE_RECURSE "${prefix}")

if(failure)
    message(FATAL_ERROR "${failure}")
endif()
