#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include "DeviceConfig.h"

using lumalink::StaticDeviceConfig;
static void localSetUp()
{
}

static void localTearDown()
{
}

void test_static_device_config_uses_compile_time_values()
{
    TEST_ASSERT_EQUAL_STRING(DeviceName, StaticDeviceConfig.name.c_str());
    TEST_ASSERT_EQUAL_STRING(DeviceVersion, StaticDeviceConfig.version.c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_static_device_config_uses_compile_time_values);
    return UNITY_END();
}

int run_test_a2_configuration_manager_roundtrip()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}