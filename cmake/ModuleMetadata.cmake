include(CMakeParseArguments)

set(LUMALINK_KNOWN_BUILD_TARGETS native_app native_tests pico2w)

function(_lumalink_collect_module_sources out_var)
    set(collected_sources)

    foreach(source_root IN LISTS ARGN)
        if(NOT IS_DIRECTORY "${source_root}")
            message(FATAL_ERROR "Module source root does not exist: ${source_root}")
        endif()

        file(GLOB_RECURSE root_sources CONFIGURE_DEPENDS
            "${source_root}/*.c"
            "${source_root}/*.cc"
            "${source_root}/*.cpp"
            "${source_root}/*.cxx"
        )
        list(APPEND collected_sources ${root_sources})
    endforeach()

    list(REMOVE_DUPLICATES collected_sources)
    set(${out_var} "${collected_sources}" PARENT_SCOPE)
endfunction()

function(_lumalink_collect_module_include_dirs out_var)
    set(collected_include_dirs)

    foreach(include_root IN LISTS ARGN)
        if(NOT IS_DIRECTORY "${include_root}")
            message(FATAL_ERROR "Module include root does not exist: ${include_root}")
        endif()

        list(APPEND collected_include_dirs "${include_root}")

        file(GLOB_RECURSE root_entries LIST_DIRECTORIES true CONFIGURE_DEPENDS
            "${include_root}/*"
        )
        foreach(root_entry IN LISTS root_entries)
            if(IS_DIRECTORY "${root_entry}")
                list(APPEND collected_include_dirs "${root_entry}")
            endif()
        endforeach()
    endforeach()

    list(REMOVE_DUPLICATES collected_include_dirs)
    set(${out_var} "${collected_include_dirs}" PARENT_SCOPE)
endfunction()

function(lumalink_declare_module)
    set(options)
    set(oneValueArgs NAME WEB_DIRECTORY)
    set(multiValueArgs DEPENDS TARGETS SOURCES INCLUDE_DIRS SOURCE_ROOTS INCLUDE_ROOTS)
    cmake_parse_arguments(MODULE "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(MODULE_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "lumalink_declare_module(${MODULE_NAME}) received unexpected arguments: ${MODULE_UNPARSED_ARGUMENTS}")
    endif()

    if(NOT MODULE_NAME)
        message(FATAL_ERROR "lumalink_declare_module requires NAME")
    endif()

    get_property(declared_modules GLOBAL PROPERTY LUMALINK_DECLARED_MODULES)
    if(MODULE_NAME IN_LIST declared_modules)
        message(FATAL_ERROR "Duplicate module declaration for '${MODULE_NAME}'.")
    endif()

    foreach(target_name IN LISTS MODULE_TARGETS)
        if(NOT target_name IN_LIST LUMALINK_KNOWN_BUILD_TARGETS)
            message(FATAL_ERROR
                "Module '${MODULE_NAME}' declares unsupported target '${target_name}'. "
                "Known targets: ${LUMALINK_KNOWN_BUILD_TARGETS}"
            )
        endif()
    endforeach()

    if(MODULE_SOURCE_ROOTS)
        _lumalink_collect_module_sources(expanded_module_sources ${MODULE_SOURCE_ROOTS})
        list(APPEND MODULE_SOURCES ${expanded_module_sources})
    endif()

    if(MODULE_INCLUDE_ROOTS)
        set(include_roots ${MODULE_INCLUDE_ROOTS})
    elseif(MODULE_SOURCE_ROOTS)
        set(include_roots ${MODULE_SOURCE_ROOTS})
    else()
        set(include_roots)
    endif()

    if(include_roots)
        _lumalink_collect_module_include_dirs(expanded_module_include_dirs ${include_roots})
        list(APPEND MODULE_INCLUDE_DIRS ${expanded_module_include_dirs})
    endif()

    list(REMOVE_DUPLICATES MODULE_SOURCES)
    list(REMOVE_DUPLICATES MODULE_INCLUDE_DIRS)

    foreach(source_path IN LISTS MODULE_SOURCES)
        if(NOT EXISTS "${source_path}")
            message(FATAL_ERROR "Module '${MODULE_NAME}' declares missing source file: ${source_path}")
        endif()
    endforeach()

    foreach(include_path IN LISTS MODULE_INCLUDE_DIRS)
        if(NOT IS_DIRECTORY "${include_path}")
            message(FATAL_ERROR "Module '${MODULE_NAME}' declares missing include directory: ${include_path}")
        endif()
    endforeach()

    if(MODULE_WEB_DIRECTORY AND NOT IS_DIRECTORY "${MODULE_WEB_DIRECTORY}")
        message(FATAL_ERROR "Module '${MODULE_NAME}' declares missing web directory: ${MODULE_WEB_DIRECTORY}")
    endif()

    set_property(GLOBAL APPEND PROPERTY LUMALINK_DECLARED_MODULES "${MODULE_NAME}")
    set_property(GLOBAL PROPERTY "LUMALINK_MODULE_${MODULE_NAME}_DEPENDS" "${MODULE_DEPENDS}")
    set_property(GLOBAL PROPERTY "LUMALINK_MODULE_${MODULE_NAME}_TARGETS" "${MODULE_TARGETS}")
    set_property(GLOBAL PROPERTY "LUMALINK_MODULE_${MODULE_NAME}_SOURCES" "${MODULE_SOURCES}")
    set_property(GLOBAL PROPERTY "LUMALINK_MODULE_${MODULE_NAME}_INCLUDE_DIRS" "${MODULE_INCLUDE_DIRS}")
    set_property(GLOBAL PROPERTY "LUMALINK_MODULE_${MODULE_NAME}_WEB_DIRECTORY" "${MODULE_WEB_DIRECTORY}")
endfunction()

macro(_lumalink_visit_module module_name active_target enabled_var ordered_var visited_var visiting_var)
    if(NOT "${module_name}" IN_LIST ${visited_var})
        if("${module_name}" IN_LIST ${visiting_var})
            message(FATAL_ERROR "Dependency cycle detected while ordering modules at '${module_name}'.")
        endif()

        if(NOT "${module_name}" IN_LIST ${enabled_var})
            message(FATAL_ERROR "Module dependency '${module_name}' is required but not enabled for target '${active_target}'.")
        endif()

        get_property(module_targets GLOBAL PROPERTY "LUMALINK_MODULE_${module_name}_TARGETS")
        if(module_targets AND NOT "${active_target}" IN_LIST module_targets)
            message(FATAL_ERROR
                "Module '${module_name}' is enabled for target '${active_target}', but its declaration only supports: ${module_targets}"
            )
        endif()

        list(APPEND ${visiting_var} "${module_name}")

        get_property(module_dependencies GLOBAL PROPERTY "LUMALINK_MODULE_${module_name}_DEPENDS")
        foreach(module_dependency IN LISTS module_dependencies)
            _lumalink_visit_module("${module_dependency}" "${active_target}" ${enabled_var} ${ordered_var} ${visited_var} ${visiting_var})
        endforeach()

        list(REMOVE_ITEM ${visiting_var} "${module_name}")
        list(APPEND ${visited_var} "${module_name}")
        list(APPEND ${ordered_var} "${module_name}")
    endif()
endmacro()

function(lumalink_collect_modules active_target)
    set(options)
    set(oneValueArgs ORDERED_MODULES_OUT SOURCES_OUT INCLUDE_DIRS_OUT)
    set(multiValueArgs ENABLED_MODULES)
    cmake_parse_arguments(COLLECT "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(NOT COLLECT_ORDERED_MODULES_OUT OR NOT COLLECT_SOURCES_OUT OR NOT COLLECT_INCLUDE_DIRS_OUT)
        message(FATAL_ERROR "lumalink_collect_modules requires ORDERED_MODULES_OUT, SOURCES_OUT, and INCLUDE_DIRS_OUT")
    endif()

    get_property(declared_modules GLOBAL PROPERTY LUMALINK_DECLARED_MODULES)
    foreach(module_name IN LISTS COLLECT_ENABLED_MODULES)
        if(NOT module_name IN_LIST declared_modules)
            message(FATAL_ERROR "Target '${active_target}' enables undeclared module '${module_name}'.")
        endif()
    endforeach()

    set(ordered_modules)
    set(visited_modules)
    set(visiting_modules)

    foreach(module_name IN LISTS COLLECT_ENABLED_MODULES)
        _lumalink_visit_module("${module_name}" "${active_target}" COLLECT_ENABLED_MODULES ordered_modules visited_modules visiting_modules)
    endforeach()

    set(selected_sources)
    set(selected_include_dirs)
    foreach(module_name IN LISTS ordered_modules)
        get_property(module_sources GLOBAL PROPERTY "LUMALINK_MODULE_${module_name}_SOURCES")
        get_property(module_include_dirs GLOBAL PROPERTY "LUMALINK_MODULE_${module_name}_INCLUDE_DIRS")
        list(APPEND selected_sources ${module_sources})
        list(APPEND selected_include_dirs ${module_include_dirs})
    endforeach()

    list(REMOVE_DUPLICATES selected_sources)
    list(REMOVE_DUPLICATES selected_include_dirs)

    set(${COLLECT_ORDERED_MODULES_OUT} "${ordered_modules}" PARENT_SCOPE)
    set(${COLLECT_SOURCES_OUT} "${selected_sources}" PARENT_SCOPE)
    set(${COLLECT_INCLUDE_DIRS_OUT} "${selected_include_dirs}" PARENT_SCOPE)
endfunction()