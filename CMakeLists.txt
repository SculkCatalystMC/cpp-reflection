cmake_minimum_required(VERSION 3.20)

project(Reflection VERSION 2.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(REFLECTION_BUILD_TESTS "Build test executable" OFF)
option(REFLECTION_ENABLE_JSONC "Enable JSONC reflection with libjsonc" OFF)
option(REFLECTION_ENABLE_JSON "Enable JSON reflection with simdjson" OFF)
option(REFLECTION_ENABLE_YAML "Enable YAML reflection with libfyaml" OFF)
option(REFLECTION_ENABLE_TOML "Enable TOML reflection with toml11" OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # Match xmake default on Windows: /MD
    cmake_policy(SET CMP0091 NEW)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

# Header-only library target
add_library(reflection INTERFACE)
add_library(reflection::reflection ALIAS reflection)

target_include_directories(reflection
    INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_compile_features(reflection INTERFACE cxx_std_23)

if(WIN32)
    target_compile_definitions(reflection INTERFACE NOMINMAX UNICODE)
endif()

if(MSVC)
    target_compile_options(reflection INTERFACE /utf-8 /W4)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(reflection INTERFACE -Wall -Wextra)
endif()

if(REFLECTION_ENABLE_TOML)
    include(FetchContent)
    FetchContent_Declare(toml11
        GIT_REPOSITORY https://github.com/ToruNiina/toml11.git
        GIT_TAG v4.4.0
        SOURCE_SUBDIR reflection-no-subproject)
    FetchContent_MakeAvailable(toml11)

    set(toml11_sources
        color context comments datetime error_info format literal location parser
        region scanner serializer skip source_location syntax types value_t)
    list(TRANSFORM toml11_sources PREPEND "${toml11_SOURCE_DIR}/src/")
    list(TRANSFORM toml11_sources APPEND ".cpp")
    add_library(reflection_toml11 STATIC ${toml11_sources})
    set_target_properties(reflection_toml11 PROPERTIES
        EXPORT_NAME toml11 CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_CLANG_TIDY "")
    target_compile_definitions(reflection_toml11 PUBLIC TOML11_COMPILE_SOURCES)
    target_include_directories(reflection_toml11 SYSTEM PUBLIC
        $<BUILD_INTERFACE:${toml11_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/reflection-deps>)

    if(MSVC)
        target_compile_options(reflection_toml11 PUBLIC /utf-8 /Zc:preprocessor)
    endif()

    add_library(reflection_toml INTERFACE)
    add_library(reflection::toml ALIAS reflection_toml)
    set_target_properties(reflection_toml PROPERTIES EXPORT_NAME toml)
    target_link_libraries(reflection_toml INTERFACE reflection::reflection reflection_toml11)
endif()

if(REFLECTION_ENABLE_JSON)
    include(FetchContent)
    FetchContent_Declare(
        simdjson
        GIT_REPOSITORY https://github.com/simdjson/simdjson.git
        GIT_TAG v5.4.1
    )

    function(reflection_fetch_simdjson)
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_TESTING OFF)
        set(CMAKE_CXX_CLANG_TIDY "")
        set(SIMDJSON_INSTALL ON)
        set(SIMDJSON_DEVELOPER_MODE OFF)
        set(SIMDJSON_BUILD_TOOLS OFF)
        set(SIMDJSON_BUILD_STATIC_LIB OFF)
        set(SIMDJSON_ALLOW_TRAILING_COMMAS OFF)
        set(SIMDJSON_ENABLE_NAN_INF OFF)
        FetchContent_MakeAvailable(simdjson)
        set(simdjson_SOURCE_DIR "${simdjson_SOURCE_DIR}" PARENT_SCOPE)
    endfunction()

    reflection_fetch_simdjson()
    target_include_directories(simdjson SYSTEM INTERFACE $<BUILD_INTERFACE:${simdjson_SOURCE_DIR}/include>)
    get_target_property(reflection_simdjson_type simdjson::simdjson TYPE)

    if(NOT reflection_simdjson_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "Reflection requires a static simdjson target")
    endif()

    add_library(reflection_json INTERFACE)
    add_library(reflection::json ALIAS reflection_json)
    set_target_properties(reflection_json PROPERTIES EXPORT_NAME json)
    target_link_libraries(reflection_json INTERFACE reflection::reflection
        $<BUILD_INTERFACE:simdjson::simdjson>
        $<INSTALL_INTERFACE:simdjson::simdjson>)
endif()

if(REFLECTION_ENABLE_YAML)
    enable_language(C)
    include(FetchContent)
    FetchContent_Declare(
        libfyaml
        GIT_REPOSITORY https://github.com/pantoniou/libfyaml.git
        GIT_TAG v1.0.0-rc2
    )

    function(reflection_fetch_libfyaml)
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_TESTING OFF)
        set(CMAKE_C_CLANG_TIDY "")
        set(CMAKE_CXX_CLANG_TIDY "")
        set(ENABLE_GENERIC OFF)
        set(ENABLE_REFLECTION OFF)
        set(ENABLE_NETWORK OFF)
        set(ENABLE_PYTHON_BINDINGS OFF)
        set(LIBFYAML_ENABLE_TAGS OFF)
        FetchContent_MakeAvailable(libfyaml)
        set_property(DIRECTORY "${libfyaml_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)
        set_target_properties(fy-tool fyaml_static PROPERTIES EXCLUDE_FROM_ALL TRUE)
        set(libfyaml_SOURCE_DIR "${libfyaml_SOURCE_DIR}" PARENT_SCOPE)
    endfunction()

    reflection_fetch_libfyaml()
    get_target_property(reflection_libfyaml_type libfyaml::libfyaml TYPE)

    if(NOT reflection_libfyaml_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "Reflection requires a static libfyaml target")
    endif()

    if(MSVC)
        target_compile_options(fyaml PRIVATE /utf-8)

        if(TARGET b3portable)
            target_compile_options(b3portable PRIVATE /utf-8)
        endif()

        # The relocation function only compares addresses; no atomic object is accessed through these pointers.
        set(dedup_source "${libfyaml_SOURCE_DIR}/src/allocator/fy-allocator-dedup.c")
        set(dedup_patched "${CMAKE_CURRENT_BINARY_DIR}/reflection-fyaml/fy-allocator-dedup.c")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${dedup_source}")
        file(READ "${dedup_source}" dedup_content)

        foreach(member IN ITEMS bloom_id buckets)
            set(original "fy_arena_reloc_ptr(arenas, num_arenas, start, size, dtd->${member})")
            set(replacement "fy_arena_reloc_ptr(arenas, num_arenas, start, size, (const void *)dtd->${member})")
            string(FIND "${dedup_content}" "${original}" match)

            if(match EQUAL -1)
                message(FATAL_ERROR "libfyaml relocation source changed; review the MSVC atomic pointer fix")
            endif()

            string(REPLACE "${original}" "${replacement}" dedup_content "${dedup_content}")
        endforeach()

        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/reflection-fyaml")

        if(EXISTS "${dedup_patched}")
            file(READ "${dedup_patched}" existing_dedup_content)
        endif()

        if(NOT "${dedup_content}" STREQUAL "${existing_dedup_content}")
            file(WRITE "${dedup_patched}" "${dedup_content}")
        endif()

        get_target_property(fyaml_sources fyaml SOURCES)
        list(FIND fyaml_sources "src/allocator/fy-allocator-dedup.c" dedup_index)

        if(dedup_index EQUAL -1)
            message(FATAL_ERROR "libfyaml dedup source not found; review the MSVC atomic pointer fix")
        endif()

        list(REMOVE_AT fyaml_sources ${dedup_index})
        list(APPEND fyaml_sources "${dedup_patched}")
        set_property(TARGET fyaml PROPERTY SOURCES "${fyaml_sources}")
    endif()

    set_target_properties(fyaml PROPERTIES PUBLIC_HEADER "${libfyaml_SOURCE_DIR}/include/libfyaml.h")
    add_library(reflection_yaml INTERFACE)
    add_library(reflection::yaml ALIAS reflection_yaml)
    set_target_properties(reflection_yaml PROPERTIES EXPORT_NAME yaml)
    target_link_libraries(reflection_yaml INTERFACE reflection::reflection
        $<BUILD_INTERFACE:libfyaml::libfyaml>
        $<INSTALL_INTERFACE:reflection::fyaml>)
endif()

if(REFLECTION_ENABLE_JSONC)
    include(FetchContent)
    add_library(reflection_jsonc INTERFACE)
    add_library(reflection::jsonc ALIAS reflection_jsonc)
    set_target_properties(reflection_jsonc PROPERTIES EXPORT_NAME jsonc)
    target_link_libraries(reflection_jsonc INTERFACE reflection::reflection)
    target_include_directories(reflection_jsonc INTERFACE
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/reflection-deps>
    )
    target_compile_definitions(reflection_jsonc INTERFACE $<INSTALL_INTERFACE:JSONC_USE_EXPECTED>)

    # Disable JSONC C API in this project; only C++ API is needed.
    set(JSONC_BUILD_C_API OFF CACHE BOOL "Build the JSONC C API")

    if(DEFINED JSONC_USE_EXPECTED AND NOT JSONC_USE_EXPECTED)
        message(FATAL_ERROR "Reflection requires JSONC_USE_EXPECTED=ON")
    endif()

    set(JSONC_USE_EXPECTED ON CACHE BOOL "Use explicit JSONC errors")
    FetchContent_Declare(
        libjsonc
        GIT_REPOSITORY https://github.com/SculkCatalystMC/libjsonc.git
        GIT_TAG v2.1.0
    )

    function(reflection_fetch_libjsonc)
        set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_TESTING OFF)
        set(JSONC_BUILD_C_API OFF)
        set(JSONC_BUILD_SHARED_LIBRARY OFF)
        set(JSONC_NO_EXCEPTION OFF)
        set(JSONC_ENABLE_TEST OFF)
        set(JSONC_BUILD_JSON_COMPARISON_BENCHMARK OFF)
        FetchContent_MakeAvailable(libjsonc)
        set(libjsonc_SOURCE_DIR "${libjsonc_SOURCE_DIR}" PARENT_SCOPE)
        set(tsl_ordered_map_SOURCE_DIR "${tsl_ordered_map_SOURCE_DIR}" PARENT_SCOPE)
    endfunction()

    reflection_fetch_libjsonc()

    if(NOT TARGET libjsonc::libjsonc AND NOT TARGET libjsonc)
        message(FATAL_ERROR "libjsonc fetch failed or target is unavailable.")
    endif()

    if(NOT JSONC_MAX_PARSE_DEPTH STREQUAL "")
        target_compile_definitions(reflection_jsonc INTERFACE "$<INSTALL_INTERFACE:JSONC_MAX_PARSE_DEPTH=${JSONC_MAX_PARSE_DEPTH}>")
    endif()

    target_link_libraries(reflection_jsonc INTERFACE $<BUILD_INTERFACE:libjsonc::libjsonc>)
endif()

if(REFLECTION_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_executable(reflection_tests test/main.cpp test/test_properties.cpp test/test_contracts.cpp)

    target_include_directories(reflection_tests PRIVATE test)
    target_link_libraries(reflection_tests PRIVATE reflection::reflection)

    if(REFLECTION_ENABLE_JSONC)
        target_sources(reflection_tests PRIVATE test/test_jsonc.cpp)
        target_compile_definitions(reflection_tests PRIVATE REFLECTION_TEST_JSONC)
        target_link_libraries(reflection_tests PRIVATE reflection::jsonc)
    endif()

    if(REFLECTION_ENABLE_JSON)
        target_sources(reflection_tests PRIVATE test/test_json.cpp)
        target_compile_definitions(reflection_tests PRIVATE REFLECTION_TEST_JSON)
        target_link_libraries(reflection_tests PRIVATE reflection::json)
    endif()

    if(REFLECTION_ENABLE_YAML)
        target_sources(reflection_tests PRIVATE test/test_yaml.cpp)
        target_compile_definitions(reflection_tests PRIVATE REFLECTION_TEST_YAML)
        target_link_libraries(reflection_tests PRIVATE reflection::yaml)
    endif()

    if(REFLECTION_ENABLE_TOML)
        target_sources(reflection_tests PRIVATE test/test_toml.cpp)
        target_compile_definitions(reflection_tests PRIVATE REFLECTION_TEST_TOML)
        target_link_libraries(reflection_tests PRIVATE reflection::toml)
    endif()

    add_test(NAME reflection_tests COMMAND reflection_tests)
    set_tests_properties(reflection_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

    if(REFLECTION_ENABLE_TOML)
        add_test(NAME reflection_toml_install
            COMMAND ${CMAKE_COMMAND}
            "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DCONFIG=$<CONFIG>"
            "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/test/check_toml_install.cmake")
    endif()

    add_test(NAME reflection_header_install
        COMMAND ${CMAKE_COMMAND}
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        "-DINSTALL_INCLUDEDIR=${CMAKE_INSTALL_INCLUDEDIR}"
        "-DCONFIG=$<CONFIG>"
        "-DENABLE_JSON=${REFLECTION_ENABLE_JSON}"
        "-DENABLE_JSONC=${REFLECTION_ENABLE_JSONC}"
        "-DENABLE_YAML=${REFLECTION_ENABLE_YAML}"
        "-DENABLE_TOML=${REFLECTION_ENABLE_TOML}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/test/check_header_install.cmake")

    if(MSVC)
        target_compile_options(reflection_tests PRIVATE /EHsc)

        if(CMAKE_CXX_CLANG_TIDY)
            # clang-tidy does not reliably inherit clang-cl's exception mode from the compile command.
            set_property(TARGET reflection_tests APPEND PROPERTY CXX_CLANG_TIDY
                "--extra-arg=/EHsc"
            )
        endif()
    elseif(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(reflection_tests PRIVATE -Wa,-mbig-obj)
    endif()

    if(MSVC)
        target_compile_options(reflection_tests PRIVATE $<$<CONFIG:Release>:/O2>)
    else()
        target_compile_options(reflection_tests PRIVATE $<$<CONFIG:Release>:-O3>)
    endif()
endif()

install(TARGETS reflection EXPORT reflectionTargets)

file(GLOB reflection_core_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/include/sculk/reflection/*.hpp")
install(FILES ${reflection_core_headers}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
    COMPONENT reflection-headers)
install(DIRECTORY include/sculk/reflection/detail include/sculk/reflection/utils
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
    COMPONENT reflection-headers)
install(DIRECTORY include/sculk/reflection/properties
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
    COMPONENT reflection-headers)

if(REFLECTION_ENABLE_JSONC)
    install(DIRECTORY include/sculk/reflection/jsonc
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
        COMPONENT reflection-headers)
    install(TARGETS reflection_jsonc EXPORT reflectionTargets)
    install(DIRECTORY "${libjsonc_SOURCE_DIR}/include/sculk/jsonc"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/reflection-deps/sculk"
    )

    if(JSONC_USE_TSL_ORDERED_MAP)
        target_compile_definitions(reflection_jsonc INTERFACE $<INSTALL_INTERFACE:JSONC_USE_TSL_ORDERED_MAP>)
        install(DIRECTORY "${tsl_ordered_map_SOURCE_DIR}/include/tsl"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/reflection-deps"
        )
    endif()

    install(FILES "${libjsonc_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/reflection/licenses" RENAME libjsonc.txt)

    if(JSONC_USE_TSL_ORDERED_MAP)
        install(FILES "${tsl_ordered_map_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/reflection/licenses" RENAME tsl-ordered-map.txt)
    endif()
endif()

if(REFLECTION_ENABLE_JSON)
    install(DIRECTORY include/sculk/reflection/json
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
        COMPONENT reflection-headers)
    install(TARGETS reflection_json EXPORT reflectionTargets)
    install(DIRECTORY "${simdjson_SOURCE_DIR}/include/" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(FILES "${simdjson_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/reflection/licenses" RENAME simdjson.txt)
endif()

if(REFLECTION_ENABLE_YAML)
    install(DIRECTORY include/sculk/reflection/yaml
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
        COMPONENT reflection-headers)
    install(TARGETS reflection_yaml fyaml EXPORT reflectionTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(DIRECTORY "${libfyaml_SOURCE_DIR}/include/libfyaml" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(FILES "${libfyaml_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/reflection/licenses" RENAME libfyaml.txt)
endif()

if(REFLECTION_ENABLE_TOML)
    install(DIRECTORY include/sculk/reflection/toml
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/sculk/reflection
        COMPONENT reflection-headers)
    install(TARGETS reflection_toml reflection_toml11 EXPORT reflectionTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(DIRECTORY "${toml11_SOURCE_DIR}/include/toml11"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/reflection-deps")
    install(FILES "${toml11_SOURCE_DIR}/LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/reflection/licenses" RENAME toml11.txt)
endif()

install(EXPORT reflectionTargets
    FILE reflectionTargets.cmake
    NAMESPACE reflection::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/reflection
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/reflectionConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/reflectionConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/reflection"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/reflectionConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/reflectionConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/reflectionConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/reflection"
)
