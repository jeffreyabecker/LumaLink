cmake_minimum_required(VERSION 3.30)

if(WIN32 AND NOT MSVC)
    set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON CACHE BOOL "Force Ninja response files for long MinGW command lines" FORCE)
endif()

project(LumaLinkNative LANGUAGES C CXX)

include(CTest)
include(FetchContent)
include(cmake/ModuleMetadata.cmake)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

option(LUMALINK_BUILD_NATIVE_APP "Build the native app executable" ON)
option(LUMALINK_BUILD_NATIVE_TESTS "Build the consolidated native test executable" ON)
option(LUMALINK_BUILD_NATIVE_TESTS_NO_OPENAPI "Build the native test variant with OpenAPI disabled" OFF)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(LUMALINK_ENABLED_MODULES_NATIVE_APP
    outputs
    http
    effects_core
    fire
    presets
    frontend_render_stream
    frontend_core
    frontend_outputs
    frontend_palettes_manager
    frontend_scenes_manager
)
set(LUMALINK_ENABLED_MODULES_NATIVE_TESTS
    outputs
    http
    effects_core
    fire
    presets
    frontend_render_stream
    frontend_core
    frontend_outputs
    frontend_palettes_manager
    frontend_scenes_manager
)
set(LUMALINK_ENABLED_MODULES_PICO2W
    outputs
    http
    effects_core
    fire
    presets
    frontend_render_stream
    frontend_core
    frontend_outputs
    frontend_palettes_manager
    frontend_scenes_manager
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
file(GLOB LUMALINK_MODULE_DECLARATIONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/modules/*/Module.cmake")

foreach(module_declaration IN LISTS LUMALINK_MODULE_DECLARATIONS)
    include("${module_declaration}")
endforeach()

set(LUMALINK_DECLARED_MODULE_MANIFEST
    "${CMAKE_CURRENT_BINARY_DIR}/generated/module/module-declarations.generated.json"
)
lumalink_write_declared_module_manifest(OUTPUT_PATH "${LUMALINK_DECLARED_MODULE_MANIFEST}")

execute_process(
    COMMAND
        "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_module_metadata.py"
        --root "${CMAKE_CURRENT_SOURCE_DIR}"
        --declared-manifest "${LUMALINK_DECLARED_MODULE_MANIFEST}"
    RESULT_VARIABLE lumalink_module_metadata_validation_result
    OUTPUT_VARIABLE lumalink_module_metadata_validation_stdout
    ERROR_VARIABLE lumalink_module_metadata_validation_stderr
)

if(NOT lumalink_module_metadata_validation_result EQUAL 0)
    message(FATAL_ERROR
        "Module metadata validation failed.\n"
        "${lumalink_module_metadata_validation_stdout}"
        "${lumalink_module_metadata_validation_stderr}"
    )
endif()

function(get_lumalink_enabled_modules active_target out_var)
    if(active_target STREQUAL "native_app")
        set(enabled_modules ${LUMALINK_ENABLED_MODULES_NATIVE_APP})
    elseif(active_target STREQUAL "native_tests")
        set(enabled_modules ${LUMALINK_ENABLED_MODULES_NATIVE_TESTS})
    elseif(active_target STREQUAL "pico2w")
        set(enabled_modules ${LUMALINK_ENABLED_MODULES_PICO2W})
    else()
        message(FATAL_ERROR "Unsupported active target '${active_target}'.")
    endif()

    set(${out_var} "${enabled_modules}" PARENT_SCOPE)
endfunction()

function(configure_lumalink_module_profile active_target)
    get_lumalink_enabled_modules("${active_target}" enabled_modules)

    set(profile_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/${active_target}")
    set(selection_manifest "${profile_dir}/module/module-selection.generated.json")

    lumalink_write_module_selection_manifest(
        "${active_target}"
        ENABLED_MODULES ${enabled_modules}
        OUTPUT_PATH "${selection_manifest}"
    )

    set_property(GLOBAL PROPERTY "LUMALINK_PROFILE_${active_target}_SELECTION_MANIFEST" "${selection_manifest}")

    if("frontend_core" IN_LIST enabled_modules)
        add_custom_target(web_module_aliases_${active_target}
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/modules/frontend_core/web/build-generated"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_web_module_aliases.py"
                --root "${CMAKE_CURRENT_SOURCE_DIR}"
                --target "${active_target}"
                --selection-manifest "${selection_manifest}"
                --output "${CMAKE_CURRENT_SOURCE_DIR}/modules/frontend_core/web/build-generated/module-aliases.generated.json"
            DEPENDS
                "${selection_manifest}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_web_module_aliases.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/module_config.py"
                ${PROJECT_MODULE_METADATA}
            VERBATIM
        )
    endif()
endfunction()

configure_lumalink_module_profile(native_app)
configure_lumalink_module_profile(native_tests)
configure_lumalink_module_profile(pico2w)

set(LUMALINK_WEB_BUILD_GENERATED_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/frontend_core/web/build-generated"
)
set(LUMALINK_WEB_MODULE_ALIASES_FILE
    "${LUMALINK_WEB_BUILD_GENERATED_DIR}/module-aliases.generated.json"
)

add_custom_target(lumalink_clean
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_SOURCE_DIR}/.out/app_runtime_data"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_CURRENT_SOURCE_DIR}/.out/effects.json"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_CURRENT_SOURCE_DIR}/.out/openapi.json"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${CMAKE_CURRENT_SOURCE_DIR}/.out/palettes.json"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${LUMALINK_WEB_MODULE_ALIASES_FILE}"
    COMMENT "Removing LumaLink generated manifests, runtime data, and web alias metadata"
)

# BLD-43: Configure-time module selection summary.
# These messages make the resolved module set inspectable from configure output
# without needing to read generated manifests or CMake internals.
foreach(_lumalink_diag_target IN ITEMS native_app native_tests pico2w)
    get_lumalink_enabled_modules("${_lumalink_diag_target}" _lumalink_diag_modules)
    string(JOIN ", " _lumalink_diag_list ${_lumalink_diag_modules})
    message(STATUS "LumaLink [${_lumalink_diag_target}] modules: ${_lumalink_diag_list}")
endforeach()
unset(_lumalink_diag_target)
unset(_lumalink_diag_modules)
unset(_lumalink_diag_list)

set(BUILD_TESTS OFF CACHE BOOL "Disable dependency-native tests when consuming dependencies from LumaLink" FORCE)
set(LUMALINK_JSON_BUILD_TESTS OFF CACHE BOOL "Disable lumalink-json tests in the LumaLink superbuild" FORCE)
set(LUMALINK_JSON_INSTALL OFF CACHE BOOL "Disable lumalink-json install rules in the LumaLink superbuild" FORCE)

FetchContent_Declare(
    lumalink_dep_lumawave
    GIT_REPOSITORY https://github.com/jeffreyabecker/LumaWave.git
    GIT_TAG 2.8.6
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    lumalink_dep_lumalink_platform
    GIT_REPOSITORY https://github.com/jeffreyabecker/lumalink-platform.git
    GIT_TAG v0.9.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    lumalink_dep_lumalink_json
    GIT_REPOSITORY https://github.com/jeffreyabecker/lumalink-json.git
    GIT_TAG v0.12.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    lumalink_dep_lumalink_http_source
    GIT_REPOSITORY https://github.com/jeffreyabecker/adv-http.git
    GIT_TAG v0.9.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR __lumalink_do_not_add_subdirectory__
)

FetchContent_Declare(
    lumalink_dep_unity_source
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR __lumalink_do_not_add_subdirectory__
)

FetchContent_MakeAvailable(
    lumalink_dep_lumawave
    lumalink_dep_lumalink_platform
    lumalink_dep_lumalink_json
    lumalink_dep_lumalink_http_source
    lumalink_dep_unity_source
)

set(LUMAWAVE_SOURCE_DIR "${lumalink_dep_lumawave_SOURCE_DIR}")
set(LUMALINK_PLATFORM_SOURCE_DIR "${lumalink_dep_lumalink_platform_SOURCE_DIR}")
set(LUMALINK_HTTP_SOURCE_DIR "${lumalink_dep_lumalink_http_source_SOURCE_DIR}")
set(LUMALINK_JSON_SOURCE_DIR "${lumalink_dep_lumalink_json_SOURCE_DIR}")
set(LUMALINK_UNITY_SOURCE_DIR "${lumalink_dep_unity_source_SOURCE_DIR}")
set(LUMALINK_BOOST_PFR_SOURCE_DIR "${boost_pfr_SOURCE_DIR}")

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

set(LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS_DEF "LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS=5")
if(DEFINED ENV{LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS})
    set(LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS_DEF
        "LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS=$ENV{LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS}"
    )
endif()

target_link_libraries(lumalink_http PUBLIC ArduinoJson)
target_compile_definitions(lumalink_http PUBLIC
    LUMALINK_HTTP_ENABLE_ARDUINO_JSON=1
    ${LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS_DEF}
)

if(TARGET llhttp::llhttp)
    target_link_libraries(lumalink_http PUBLIC llhttp::llhttp)
endif()

if(WIN32)
    target_link_libraries(lumalink_http PRIVATE ws2_32)
endif()

if(NOT LUMALINK_UNITY_SOURCE_DIR STREQUAL "")
    add_library(unity_native STATIC "${LUMALINK_UNITY_SOURCE_DIR}/src/unity.c")
    target_include_directories(unity_native PUBLIC "${LUMALINK_UNITY_SOURCE_DIR}/src")
    add_library(unity::unity ALIAS unity_native)
endif()

file(GLOB_RECURSE LUMALINK_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
list(REMOVE_ITEM LUMALINK_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main_arduino.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main_native.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/ArduinoBoardIndicator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/ArduinoRuntimeBootstrap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/arduino/FreeRTOSTaskRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeRuntimeBootstrap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeRuntimeHost.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/native/NativeTaskRuntime.cpp"
)

set(LUMALINK_NATIVE_RUNTIME_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware/NativeRuntimeHost.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware/NativeTaskRuntime.cpp"
)
set(LUMALINK_NATIVE_RUNTIME_INCLUDE_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/native_runtime/firmware"
)
# BLD-42: modules/native_runtime/ is a deliberate build exception.
# It has no Module.cmake declaration and is not part of the enabled-module selection system.
# Its sources are always linked into every native build target; no per-target gating is needed
# because native_runtime is only ever compiled in native (non-Arduino) builds.
# If native_runtime ever needs to be conditionally excluded, add a Module.cmake and move it
# into the normal enabled-module flow at that time.

function(add_lumalink_native_support_library target_name active_target)
    set(registry_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/${active_target}")
    set(registry_file "${registry_dir}/module/ModuleRegistry.h")
    get_property(selection_manifest GLOBAL PROPERTY "LUMALINK_PROFILE_${active_target}_SELECTION_MANIFEST")

    get_lumalink_enabled_modules("${active_target}" enabled_modules)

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
        ${LUMALINK_CORE_SOURCES}
        ${LUMALINK_NATIVE_RUNTIME_SOURCES}
        ${selected_module_sources}
    )
    add_dependencies(${target_name} ${target_name}_module_registry)

    target_include_directories(${target_name}
        PUBLIC
            "${registry_dir}"
            "${CMAKE_CURRENT_SOURCE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${LUMALINK_BOOST_PFR_SOURCE_DIR}/include"
                ${LUMALINK_NATIVE_RUNTIME_INCLUDE_DIRS}
                ${selected_module_include_dirs}
    )

    set(_lumalink_extra_defs "")
    if(DEFINED ENV{LUMALINK_LOG_MIN_LEVEL})
        list(APPEND _lumalink_extra_defs "LUMALINK_LOG_MIN_LEVEL=$ENV{LUMALINK_LOG_MIN_LEVEL}")
    endif()
    if(DEFINED ENV{LUMALINK_TRACE_RENDER_FRAME})
        list(APPEND _lumalink_extra_defs "LUMALINK_TRACE_RENDER_FRAME=$ENV{LUMALINK_TRACE_RENDER_FRAME}")
    endif()
    if(DEFINED ENV{LUMALINK_RENDER_TICK_PERIOD_MS})
        list(APPEND _lumalink_extra_defs "LUMALINK_RENDER_TICK_PERIOD_MS=$ENV{LUMALINK_RENDER_TICK_PERIOD_MS}")
    endif()
    if(DEFINED ENV{LUMALINK_RENDER_COMMAND_QUEUE_DEPTH})
        list(APPEND _lumalink_extra_defs "LUMALINK_RENDER_COMMAND_QUEUE_DEPTH=$ENV{LUMALINK_RENDER_COMMAND_QUEUE_DEPTH}")
    endif()
    if(DEFINED ENV{LUMALINK_ENABLE_HTTP_OPENAPI})
        list(APPEND _lumalink_extra_defs "LUMALINK_ENABLE_HTTP_OPENAPI=$ENV{LUMALINK_ENABLE_HTTP_OPENAPI}")
    endif()
    if(DEFINED ENV{LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH})
        list(APPEND _lumalink_extra_defs "LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH=$ENV{LUMALINK_PRESET_VALUE_STORE_MAX_KEY_LENGTH}")
    endif()
    if(DEFINED ENV{LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES})
        list(APPEND _lumalink_extra_defs "LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES=$ENV{LUMALINK_PRESET_VALUE_STORE_MAX_VALUE_BYTES}")
    endif()
    if(DEFINED ENV{LUMALINK_PRESET_VALUE_STORE_ROOT})
        list(APPEND _lumalink_extra_defs "LUMALINK_PRESET_VALUE_STORE_ROOT=$ENV{LUMALINK_PRESET_VALUE_STORE_ROOT}")
    endif()
    if(DEFINED ENV{LUMALINK_APP_RUNTIME_DATA_DIR})
        list(APPEND _lumalink_extra_defs "LUMALINK_APP_RUNTIME_DATA_DIR=\"$ENV{LUMALINK_APP_RUNTIME_DATA_DIR}\"")
    endif()

    target_compile_definitions(${target_name}
        PUBLIC
            LUMALINK_HTTP_ENABLE_ARDUINO_JSON=1
            ${LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS_DEF}
            LW_COLOR_MINIMUM_COMPONENT_COUNT=5
            LW_COLOR_MINIMUM_COMPONENT_SIZE=16
            LW_DISABLE_TEMPLATE_COMBINATORIAL_TYPES=1
            LW_PALETTE_DOMAIN_MAX_INDEX=1023u
            NATIVE_BUILD
            LUMALINK_PLATFORM_NATIVE=1
            ${_lumalink_extra_defs}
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

if(LUMALINK_BUILD_NATIVE_TESTS OR LUMALINK_BUILD_NATIVE_TESTS_NO_OPENAPI)
    get_lumalink_enabled_modules("native_tests" lumalink_enabled_native_test_modules)
    lumalink_collect_modules(
        "native_tests"
        ENABLED_MODULES ${lumalink_enabled_native_test_modules}
        ORDERED_MODULES_OUT lumalink_native_test_modules
        SOURCES_OUT lumalink_native_test_module_sources_unused
        INCLUDE_DIRS_OUT lumalink_native_test_module_include_dirs_unused
        TEST_SOURCES_OUT lumalink_selected_module_test_sources
        TEST_INCLUDE_DIRS_OUT lumalink_selected_module_test_include_dirs
    )

    set(LUMALINK_NATIVE_TEST_HARNESS_SOURCE
        "${CMAKE_CURRENT_SOURCE_DIR}/test/test_native/test_main.cpp"
    )
    file(GLOB_RECURSE LUMALINK_ROOT_NATIVE_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/test/test_native/*.cpp"
    )
    list(REMOVE_ITEM LUMALINK_ROOT_NATIVE_TEST_SOURCES "${LUMALINK_NATIVE_TEST_HARNESS_SOURCE}")

    set(LUMALINK_NATIVE_TEST_SUITE_SOURCES
        ${LUMALINK_ROOT_NATIVE_TEST_SOURCES}
        ${lumalink_selected_module_test_sources}
    )
    list(REMOVE_DUPLICATES LUMALINK_NATIVE_TEST_SUITE_SOURCES)

    set(LUMALINK_NATIVE_TEST_REGISTRY_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/native_tests/test")
    set(LUMALINK_NATIVE_TEST_REGISTRY_HEADER "${LUMALINK_NATIVE_TEST_REGISTRY_DIR}/NativeTestRegistry.h")
    set(LUMALINK_NATIVE_TEST_REGISTRY_ARGS)
    foreach(native_test_source IN LISTS LUMALINK_NATIVE_TEST_SUITE_SOURCES)
        list(APPEND LUMALINK_NATIVE_TEST_REGISTRY_ARGS --source "${native_test_source}")
    endforeach()

    add_custom_command(
        OUTPUT "${LUMALINK_NATIVE_TEST_REGISTRY_HEADER}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${LUMALINK_NATIVE_TEST_REGISTRY_DIR}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_native_test_registry.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}"
            --output "${LUMALINK_NATIVE_TEST_REGISTRY_HEADER}"
            ${LUMALINK_NATIVE_TEST_REGISTRY_ARGS}
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_native_test_registry.py"
            ${LUMALINK_NATIVE_TEST_SUITE_SOURCES}
        COMMENT "Generating consolidated native test registry"
        VERBATIM
    )

    add_custom_target(lumalink_native_test_registry DEPENDS "${LUMALINK_NATIVE_TEST_REGISTRY_HEADER}")
endif()

if(LUMALINK_BUILD_NATIVE_APP)
    add_lumalink_native_support_library(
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

if(LUMALINK_BUILD_NATIVE_TESTS)
    add_lumalink_native_support_library(
        lumalink_native_tests_common
        native_tests
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
    )

    add_executable(lumalink_native_tests
        "${LUMALINK_NATIVE_TEST_HARNESS_SOURCE}"
        ${LUMALINK_NATIVE_TEST_SUITE_SOURCES}
    )
    add_dependencies(lumalink_native_tests lumalink_native_test_registry)
    target_link_libraries(lumalink_native_tests PRIVATE lumalink_native_tests_common)
    target_link_libraries(lumalink_native_tests PRIVATE unity::unity)
    target_include_directories(lumalink_native_tests PRIVATE
        "${LUMALINK_NATIVE_TEST_REGISTRY_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/native/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/support/include"
        ${lumalink_selected_module_test_include_dirs}
    )
    target_compile_definitions(lumalink_native_tests PRIVATE
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
    )
    if(NOT DEFINED ENV{LUMALINK_LOG_MIN_LEVEL})
        target_compile_definitions(lumalink_native_tests PRIVATE LUMALINK_LOG_MIN_LEVEL=2)
    endif()
    stage_windows_gcc_runtime(lumalink_native_tests)
    add_test(NAME lumalink_native_tests COMMAND lumalink_native_tests)
endif()

if(LUMALINK_BUILD_NATIVE_TESTS_NO_OPENAPI)
    add_lumalink_native_support_library(
        lumalink_native_tests_no_openapi_common
        native_tests
        UNIT_TEST
        NATIVE_TESTS
        LUMALINK_ENTRY_NATIVE_TESTS=1
        LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1
        LUMALINK_ENABLE_HTTP_OPENAPI=0
    )

    add_executable(lumalink_native_tests_no_openapi
        "${LUMALINK_NATIVE_TEST_HARNESS_SOURCE}"
        ${LUMALINK_NATIVE_TEST_SUITE_SOURCES}
    )
    add_dependencies(lumalink_native_tests_no_openapi lumalink_native_test_registry)
    target_link_libraries(lumalink_native_tests_no_openapi PRIVATE lumalink_native_tests_no_openapi_common)
    target_link_libraries(lumalink_native_tests_no_openapi PRIVATE unity::unity)
    target_include_directories(lumalink_native_tests_no_openapi PRIVATE
        "${LUMALINK_NATIVE_TEST_REGISTRY_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/native/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/test/support/include"
        ${lumalink_selected_module_test_include_dirs}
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