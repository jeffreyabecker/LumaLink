lumalink_declare_module(
    NAME effects_core
    DEPENDS http
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    TEST_SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/tests/native"
)