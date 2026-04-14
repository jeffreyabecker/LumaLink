lumalink_declare_module(
    NAME frontend_core
    DEPENDS http
    TARGETS native_app native_tests pico2w
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    WEB_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/web"
)