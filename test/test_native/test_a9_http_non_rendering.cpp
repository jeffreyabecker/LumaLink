#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

// Test restoration tracked in docs/backlog/task-lists/005-backend-test-restoration-backlog.md

namespace
{

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_http_non_rendering_disabled_pending_module_rewrite()
{
    TEST_IGNORE_MESSAGE("HTTP non-rendering tests disabled pending HTTP module rewrite.");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_non_rendering_disabled_pending_module_rewrite);
    return UNITY_END();
}

} // namespace

int run_test_a9_http_non_rendering()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}