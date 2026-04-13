cmake_minimum_required(VERSION 3.30)

if(WIN32 AND NOT MSVC)
    set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON CACHE BOOL "Force Ninja response files for long MinGW command lines" FORCE)
endif()

project(PicoLEDNative LANGUAGES C CXX)

include(CTest)
include(FetchContent)
include(cmake/ModuleMetadata.cmake)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

option(PICOLED_BUILD_NATIVE_APP "Build the native app executable" ON)
option(PICOLED_BUILD_NATIVE_TESTS "Build the consolidated native test executable" ON)
option(PICOLED_BUILD_NATIVE_TESTS_NO_OPENAPI "Build the native test variant with OpenAPI disabled" OFF)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(PICOLED_ENABLED_MODULES_NATIVE_APP
    outputs
    http
    effects_core
    fire
    presets
    render_stream
    web_frontend
)
set(PICOLED_ENABLED_MODULES_NATIVE_TESTS
    outputs
    http
    effects_core
    fire
    presets
    render_stream
    web_frontend
)
set(PICOLED_ENABLED_MODULES_PICO2W
    outputs
    http
    effects_core
    fire
    presets
    render_stream
    web_frontend
)
# BLD-41: Enabled-module lists live inline here in root CMakeLists.txt; this is intentional.
# CMake owns active module selection.  Moving lists to presets or profile files would
# split selection authority across files without adding clarity.  Profiles that need
# different module sets get separate list variables here.
#
# BLD-40: The pico2w profile is a metadata-only profile in root CMake.
# The embedded firmware build for pico2w is not driven by this CMakeLists.txt.
# The pico2w profile exists here to produce a correct selected-module manifest and
# web alias map for the pico2w target without compiling embedded firmware.

file(GLOB_RECURSE PROJECT_MODULE_METADATA CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/modules/*/module.json")
file(GLOB PICOLED_MODULE_DECLARATIONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/modules/*/Module.cmake")

foreach(module_declaration IN LISTS PICOLED_MODULE_DECLARATIONS)
    include("${module_declaration}")
endforeach()

set(PICOLED_DECLARED_MODULE_MANIFEST
    "${CMAKE_CURRENT_BINARY_DIR}/generated/module/module-declarations.generated.json"
)
lumalink_write_declared_module_manifest(OUTPUT_PATH "${PICOLED_DECLARED_MODULE_MANIFEST}")

execute_process(
    COMMAND
        "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_module_metadata.py"
        --root "${CMAKE_CURRENT_SOURCE_DIR}"
        --declared-manifest "${PICOLED_DECLARED_MODULE_MANIFEST}"
    RESULT_VARIABLE picoled_module_metadata_validation_result
    OUTPUT_VARIABLE picoled_module_metadata_validation_stdout
    ERROR_VARIABLE picoled_module_metadata_validation_stderr
)

if(NOT picoled_module_metadata_validation_result EQUAL 0)
    message(FATAL_ERROR
        "Module metadata validation failed.\n"
        "${picoled_module_metadata_validation_stdout}"
        "${picoled_module_metadata_validation_stderr}"
    )
endif()

function(get_picoled_enabled_modules active_target out_var)
    if(active_target STREQUAL "native_app")
        set(enabled_modules ${PICOLED_ENABLED_MODULES_NATIVE_APP})
    elseif(active_target STREQUAL "native_tests")
        set(enabled_modules ${PICOLED_ENABLED_MODULES_NATIVE_TESTS})
    elseif(active_target STREQUAL "pico2w")
        set(enabled_modules ${PICOLED_ENABLED_MODULES_PICO2W})
    else()
        message(FATAL_ERROR "Unsupported active target '${active_target}'.")
    endif()

    set(${out_var} "${enabled_modules}" PARENT_SCOPE)
endfunction()

function(configure_picoled_module_profile active_target)
    get_picoled_enabled_modules("${active_target}" enabled_modules)

    set(profile_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/${active_target}")
    set(selection_manifest "${profile_dir}/module/module-selection.generated.json")

    lumalink_write_module_selection_manifest(
        "${active_target}"
        ENABLED_MODULES ${enabled_modules}
        OUTPUT_PATH "${selection_manifest}"
    )

    set_property(GLOBAL PROPERTY "PICOLED_PROFILE_${active_target}_SELECTION_MANIFEST" "${selection_manifest}")

    add_custom_target(web_module_aliases_${active_target}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/web/build-generated"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_web_module_aliases.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}"
            --target "${active_target}"
            --selection-manifest "${selection_manifest}"
            --output "${CMAKE_CURRENT_SOURCE_DIR}/web/build-generated/module-aliases.generated.json"
        DEPENDS
            "${selection_manifest}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_web_module_aliases.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/module_config.py"
            ${PROJECT_MODULE_METADATA}
        VERBATIM
    )
endfunction()

configure_picoled_module_profile(native_app)
configure_picoled_module_profile(native_tests)
configure_picoled_module_profile(pico2w)

# BLD-43: Configure-time module selection summary.
# These messages make the resolved module set inspectable from configure output
# without needing to read generated manifests or CMake internals.
foreach(_picoled_diag_target IN ITEMS native_app native_tests pico2w)
    get_picoled_enabled_modules("${_picoled_diag_target}" _picoled_diag_modules)
    string(JOIN ", " _picoled_diag_list ${_picoled_diag_modules})
    message(STATUS "PicoLED [${_picoled_diag_target}] modules: ${_picoled_diag_list}")
endforeach()
unset(_picoled_diag_target)
unset(_picoled_diag_modules)
unset(_picoled_diag_list)

set(BUILD_TESTS OFF CACHE BOOL "Disable dependency-native tests when consuming dependencies from PicoLED" FORCE)
set(LUMALINK_JSON_BUILD_TESTS OFF CACHE BOOL "Disable lumalink-json tests in the PicoLED superbuild" FORCE)
set(LUMALINK_JSON_INSTALL OFF CACHE BOOL "Disable lumalink-json install rules in the PicoLED superbuild" FORCE)

FetchContent_Declare(
    picoled_dep_lumawave
    GIT_REPOSITORY https://github.com/jeffreyabecker/LumaWave.git
    GIT_TAG v0.9.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    picoled_dep_lumalink_platform
    GIT_REPOSITORY https://github.com/jeffreyabecker/lumalink-platform.git
    GIT_TAG v0.9.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    picoled_dep_lumalink_json
    GIT_REPOSITORY https://github.com/jeffreyabecker/lumalink-json.git
    GIT_TAG v0.9.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    picoled_dep_lumalink_http_source
    GIT_REPOSITORY https://github.com/jeffreyabecker/adv-http.git
    GIT_TAG v0.9.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR __picoled_do_not_add_subdirectory__
)

FetchContent_Declare(
    picoled_dep_unity_source
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR __picoled_do_not_add_subdirectory__
)

FetchContent_MakeAvailable(
    picoled_dep_lumawave
    picoled_dep_lumalink_platform
    picoled_dep_lumalink_json
    picoled_dep_lumalink_http_source
    picoled_dep_unity_source
)

set(LUMAWAVE_SOURCE_DIR "${picoled_dep_lumawave_SOURCE_DIR}")
set(LUMALINK_PLATFORM_SOURCE_DIR "${picoled_dep_lumalink_platform_SOURCE_DIR}")
set(LUMALINK_HTTP_SOURCE_DIR "${picoled_dep_lumalink_http_source_SOURCE_DIR}")
set(LUMALINK_JSON_SOURCE_DIR "${picoled_dep_lumalink_json_SOURCE_DIR}")
set(PICOLED_UNITY_SOURCE_DIR "${picoled_dep_unity_source_SOURCE_DIR}")

if(EXISTS "${LUMALINK_HTTP_SOURCE_DIR}/src/llhttp/CMakeLists.txt")
    set(LLHTTP_BUILD_SHARED_LIBS OFF CACHE BOOL "Build llhttp shared libraries" FORCE)
    set(LLHTTP_BUILD_STATIC_LIBS ON CACHE BOOL "Build llhttp static libraries" FORCE)
    add_subdirectory("${LUMALINK_HTTP_SOURCE_DIR}/src/llhttp" "${CMAKE_BINARY_DIR}/_deps/llhttp")
endif()

file(GLOB_RECURSE LUMALINK_HTTP_LIBRARY_SOURCES CONFIGURE_DEPENDS
    "${LUMALINK_HTTP_SOURCE_DIR}/src/lumalink/http/*.cpp"
)

add_library(lumalink_http STATIC ${LUMALINK_HTTP_LIBRARY_SOURCES})
target_include_directories(lumalink_http
    PUBLIC
        "${LUMALINK_HTTP_SOURCE_DIR}/src"
        "${LUMALINK_HTTP_SOURCE_DIR}/src/llhttp/include"
    "${LUMALINK_PLATFORM_SOURCE_DIR}/src"
)
target_compile_features(lumalink_http PUBLIC cxx_std_23)
target_link_libraries(lumalink_http PUBLIC ArduinoJson)
target_compile_definitions(lumalink_http PUBLIC LUMALINK_HTTP_ENABLE_ARDUINO_JSON=1)

if(TARGET llhttp::llhttp)
    target_link_libraries(lumalink_http PUBLIC llhttp::llhttp)
endif()

if(WIN32)
    target_link_libraries(lumalink_http PRIVATE ws2_32)
endif()

if(NOT PICOLED_UNITY_SOURCE_DIR STREQUAL "")
    add_library(unity_native STATIC "${PICOLED_UNITY_SOURCE_DIR}/src/unity.c")
    target_include_directories(unity_native PUBLIC "${PICOLED_UNITY_SOURCE_DIR}/src")
    add_library(unity::unity ALIAS unity_native)
endif()

file(GLOB_RECURSE PICOLED_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
list(REMOVE_ITEM PICOLED_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main_arduino.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main_native.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/ArduinoBoardIndicator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/ArduinoRuntimeBootstrap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/FreeRTOSTaskRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeRuntimeBootstrap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeRuntimeHost.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeTaskRuntime.cpp"
)

set(PICOLED_NATIVE_RUNTIME_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware/NativeRuntimeHost.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware/NativeTaskRuntime.cpp"
)
set(PICOLED_NATIVE_RUNTIME_INCLUDE_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware"
)
# BLD-42: modules/native_runtime/ is a deliberate build exception.
# It has no Module.cmake declaration and is not part of the enabled-module selection system.
# Its sources are always linked into every native build target; no per-target gating is needed
# because native_runtime is only ever compiled in native (non-Arduino) builds.
# If native_runtime ever needs to be conditionally excluded, add a Module.cmake and move it
# into the normal enabled-module flow at that time.

function(add_picoled_native_support_library target_name active_target)
    set(registry_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/${active_target}")
    set(registry_file "${registry_dir}/module/ModuleRegistry.h")
    get_property(selection_manifest GLOBAL PROPERTY "PICOLED_PROFILE_${active_target}_SELECTION_MANIFEST")

    get_picoled_enabled_modules("${active_target}" enabled_modules)

    lumalink_collect_modules(
        "${active_target}"
        ENABLED_MODULES ${enabled_modules}
        ORDERED_MODULES_OUT selected_modules
        SOURCES_OUT selected_module_sources
        INCLUDE_DIRS_OUT selected_module_include_dirs
    )

    add_custom_command(
        OUTPUT "${registry_file}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${registry_dir}/module"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_module_list.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}"
            --target "${active_target}"
            --selection-manifest "${selection_manifest}"
            --output "${registry_file}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        DEPENDS
            "${selection_manifest}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_module_list.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/module_config.py"
            ${PROJECT_MODULE_METADATA}
        COMMENT "Generating ${active_target} module registry"
        VERBATIM
    )

    add_custom_target(${target_name}_module_registry DEPENDS "${registry_file}")

    add_library(${target_name} OBJECT
        ${PICOLED_CORE_SOURCES}
        ${PICOLED_NATIVE_RUNTIME_SOURCES}
        ${selected_module_sources}
    )
    add_dependencies(${target_name} ${target_name}_module_registry)

    target_include_directories(${target_name}
        PUBLIC
            "${registry_dir}"
            "${CMAKE_CURRENT_SOURCE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
                ${PICOLED_NATIVE_RUNTIME_INCLUDE_DIRS}
                ${selected_module_include_dirs}
    )

    set(_picoled_extra_defs "")
    if(DEFINED ENV{LUMALINK_LOG_MIN_LEVEL})
        list(APPEND _picoled_extra_defs "LUMALINK_LOG_MIN_LEVEL=$ENV{LUMALINK_LOG_MIN_LEVEL}")
    endif()
    if(DEFINED ENV{LUMALINK_TRACE_RENDER_FRAME})
        list(APPEND _picoled_extra_defs "LUMALINK_TRACE_RENDER_FRAME=$ENV{LUMALINK_TRACE_RENDER_FRAME}")
    endif()

    target_compile_definitions(${target_name}
        PUBLIC
            LUMALINK_HTTP_ENABLE_ARDUINO_JSON=1
            LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS=5
            LW_COLOR_MINIMUM_COMPONENT_COUNT=5
            LW_COLOR_MINIMUM_COMPONENT_SIZE=16
            LW_DISABLE_TEMPLATE_COMBINATORIAL_TYPES=1
            LW_PALETTE_DOMAIN_MAX_INDEX=1023u
            NATIVE_BUILD
            LUMALINK_PLATFORM_NATIVE=1
            ${_picoled_extra_defs}
            ${ARGN}
    )

    target_compile_features(${target_name} PUBLIC cxx_std_23)

    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /wd4100)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-exceptions)
    endif()

    target_link_libraries(${target_name}
        PUBLIC
            LumaWave::LumaWave
            lumalink::platform
            LumaLinkJson::LumaLinkJson
            lumalink_http
    )
endfunction()

function(stage_windows_gcc_runtime target_name)
    if(NOT WIN32 OR MSVC)
        return()
    endif()

    get_filename_component(cxx_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(runtime_dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        add_custom_command(
            TARGET ${target_name}
            POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${cxx_bin_dir}/${runtime_dll}"
                "$<TARGET_FILE_DIR:${target_name}>/${runtime_dll}"
            VERBATIM
        )
    endforeach()
endfunction()

if(PICOLED_BUILD_NATIVE_APP)
    add_picoled_native_support_library(
        lumalink_native_app_common
        native_app
        NATIVE_APP
        LUMALINK_ENTRY_NATIVE_APP=1
    )

    add_executable(lumalink_native_app
        "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/main_native.cpp"
    )
    target_link_libraries(lumalink_native_app PRIVATE lumalink_native_app_common)
    target_compile_definitions(lumalink_native_app PRIVATE NATIVE_APP LUMALINK_ENTRY_NATIVE_APP=1)
    set_target_properties(lumalink_native_app PROPERTIES OUTPUT_NAME "lumalink_native_app")
    stage_windows_gcc_runtime(lumalink_native_app)
endif()

if(PICOLED_BUILD_NATIVE_TESTS)
    file(GLOB PICOLED_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/test/test_native/*.cpp"
    )

    add_picoled_native_support_library(
        lumalink_native_tests_common
        native_tests
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
    )

    add_executable(lumalink_native_tests ${PICOLED_TEST_SOURCES})
    target_link_libraries(lumalink_native_tests PRIVATE lumalink_native_tests_common)
    target_link_libraries(lumalink_native_tests PRIVATE unity::unity)
    target_include_directories(lumalink_native_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/test/native/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/support/include"
    )
    target_compile_definitions(lumalink_native_tests PRIVATE
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
        LUMALINK_LOG_MIN_LEVEL=2
    )
    stage_windows_gcc_runtime(lumalink_native_tests)
    add_test(NAME lumalink_native_tests COMMAND lumalink_native_tests)
endif()

if(PICOLED_BUILD_NATIVE_TESTS_NO_OPENAPI)
    file(GLOB PICOLED_TEST_SOURCES_NO_OPENAPI CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/test/test_native/*.cpp"
    )

    add_picoled_native_support_library(
        lumalink_native_tests_no_openapi_common
        native_tests
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
        LUMALINK_ENABLE_HTTP_OPENAPI=0
    )

    add_executable(lumalink_native_tests_no_openapi ${PICOLED_TEST_SOURCES_NO_OPENAPI})
    target_link_libraries(lumalink_native_tests_no_openapi PRIVATE lumalink_native_tests_no_openapi_common)
    target_link_libraries(lumalink_native_tests_no_openapi PRIVATE unity::unity)
    target_include_directories(lumalink_native_tests_no_openapi PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/test/native/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/support/include"
    )
    target_compile_definitions(lumalink_native_tests_no_openapi PRIVATE
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
        LUMALINK_ENABLE_HTTP_OPENAPI=0
    )
    stage_windows_gcc_runtime(lumalink_native_tests_no_openapi)
    add_test(NAME lumalink_native_tests_no_openapi COMMAND lumalink_native_tests_no_openapi)
endif()