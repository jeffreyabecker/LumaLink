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

static int runUnitySuite()
{
    UNITY_BEGIN();
    TEST_IGNORE_MESSAGE("HTTP non-rendering tests disabled pending HTTP module rewrite.");
    return UNITY_END();
}

} // namespace

int run_test_a9_http_non_rendering()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}