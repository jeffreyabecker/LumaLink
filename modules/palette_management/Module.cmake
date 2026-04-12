lumalink_declare_module(
    NAME palette_management
    DEPENDS web_frontend
    TARGETS native_app pico2w
    WEB_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/web"
)