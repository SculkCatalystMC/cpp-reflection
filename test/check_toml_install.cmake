# Copyright © 2026 SculkCatalystMC. All rights reserved.
#
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
# distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
#
# SPDX-License-Identifier: MPL-2.0

string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef suffix)
set(work "${BUILD_DIR}/reflection-toml-install-check-${suffix}")
set(prefix "${work}/prefix")
set(source "${work}/source")
set(consumer_build "${work}/build")
file(MAKE_DIRECTORY "${source}")
file(WRITE "${source}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.20)
project(toml_consumer LANGUAGES CXX)
find_package(reflection CONFIG REQUIRED)
add_executable(toml_consumer main.cpp)
target_link_libraries(toml_consumer PRIVATE reflection::toml)
]=])
file(WRITE "${source}/main.cpp" [=[
#include <sculk/reflection/toml/reflection.hpp>
struct config { int value{}; };
int main() {
    auto parsed = sculk::reflection::toml::parse<config>("value = 42\n");
    return parsed && parsed->value == 42 ? 0 : 1;
}
]=])

set(install_command "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${prefix}")

if(NOT CONFIG STREQUAL "")
    list(APPEND install_command --config "${CONFIG}")
endif()

execute_process(COMMAND ${install_command} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)

if(result STREQUAL "0")
    execute_process(COMMAND "${CMAKE_COMMAND}" -S "${source}" -B "${consumer_build}"
        -G "${GENERATOR}" "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}" "-DCMAKE_PREFIX_PATH=${prefix}"
        "-DCMAKE_BUILD_TYPE=${CONFIG}" "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=${work}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
endif()

if(result STREQUAL "0")
    set(build_command "${CMAKE_COMMAND}" --build "${consumer_build}")

    if(NOT CONFIG STREQUAL "")
        list(APPEND build_command --config "${CONFIG}")
    endif()

    execute_process(COMMAND ${build_command}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
endif()

if(result STREQUAL "0")
    set(executable "${work}/toml_consumer${EXECUTABLE_SUFFIX}")

    if(NOT EXISTS "${executable}")
        set(executable "${work}/${CONFIG}/toml_consumer${EXECUTABLE_SUFFIX}")
    endif()

    execute_process(COMMAND "${executable}" RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
endif()

file(REMOVE_RECURSE "${work}")

if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Installed TOML consumer failed (${result}):\n${output}\n${error}")
endif()
