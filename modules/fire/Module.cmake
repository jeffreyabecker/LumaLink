lumalink_declare_module(
    NAME fire
    DEPENDS effects_core
    SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/firmware"
    TEST_SOURCE_ROOTS
        "${CMAKE_CURRENT_LIST_DIR}/tests/native"
)