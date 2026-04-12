lumalink_declare_module(
    NAME web_frontend
    DEPENDS http
    TARGETS native_app pico2w
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    WEB_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/web"
)