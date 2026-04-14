lumalink_declare_module(
    NAME frontend_render_stream
    DEPENDS http
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    WEB_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/web"
)