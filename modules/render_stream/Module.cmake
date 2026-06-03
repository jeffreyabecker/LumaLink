lumalink_declare_module(
    NAME render_stream
    DEPENDS http
    TARGETS native_app native_tests
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    TEST_SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/tests/native"
    WEB_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/web"
)
