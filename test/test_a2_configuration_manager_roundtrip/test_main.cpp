#include <unity.h>

#include "config/DeviceConfig.h"
#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::DeviceConfig;
using PicoLED::Test::HostFsFixture;

void setUp()
{
}

void tearDown()
{
}

void test_roundtrip_write_and_read_json_object()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    JsonDocument doc;
    JsonObject written = doc.to<JsonObject>();
    written["name"] = "alpha";
    written["brightness"] = 42;

    TEST_ASSERT_TRUE(manager.write("device", written));

    JsonObject readBack = manager.read("device");
    TEST_ASSERT_EQUAL_STRING("alpha", readBack["name"] | "");
    TEST_ASSERT_EQUAL_UINT32(42, readBack["brightness"] | 0);
}

void test_roundtrip_write_and_read_typed_config()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    DeviceConfig written;
    written.name = "beta";
    written.version = "1.2.3";

    TEST_ASSERT_TRUE(manager.write("device", written));

    DeviceConfig fallback;
    fallback.name = "fallback";
    fallback.version = "9.9.9";
    const DeviceConfig readBack = manager.read("device", fallback);
    TEST_ASSERT_EQUAL_STRING("beta", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("1.2.3", readBack.version.c_str());
}

void test_roundtrip_read_typed_config_uses_default_constructed_fallback()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    const DeviceConfig missingConfig = manager.read<DeviceConfig>("device");
    TEST_ASSERT_EQUAL_STRING("picoled", missingConfig.name.c_str());
    TEST_ASSERT_EQUAL_STRING(ProjectVersion, missingConfig.version.c_str());

    DeviceConfig written;
    written.name = "gamma";
    written.version = "2.0.0";
    TEST_ASSERT_TRUE(manager.write("device", written));

    const DeviceConfig readBack = manager.read<DeviceConfig>("device");
    TEST_ASSERT_EQUAL_STRING("gamma", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("2.0.0", readBack.version.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_roundtrip_write_and_read_json_object);
    RUN_TEST(test_roundtrip_write_and_read_typed_config);
    RUN_TEST(test_roundtrip_read_typed_config_uses_default_constructed_fallback);
    return UNITY_END();
}