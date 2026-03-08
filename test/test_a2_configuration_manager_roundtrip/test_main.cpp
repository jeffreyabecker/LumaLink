#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::Test::HostFsFixture;

namespace
{

struct DeviceConfig
{
    String name;
    bool enabled = false;

    [[nodiscard]] static DeviceConfig fromJsonObject(const JsonObject& json)
    {
        DeviceConfig config;
        config.name = json["name"] | "picoled";
        config.enabled = json["enabled"] | false;
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        static JsonDocument doc;
        doc.clear();
        JsonObject json = doc.to<JsonObject>();
        json["name"] = name.c_str();
        json["enabled"] = enabled;
        return json;
    }
};

} // namespace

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
    written.enabled = true;

    TEST_ASSERT_TRUE(manager.write("device", written));

    const DeviceConfig fallback{String("fallback"), false};
    const DeviceConfig readBack = manager.read("device", fallback);
    TEST_ASSERT_EQUAL_STRING("beta", readBack.name.c_str());
    TEST_ASSERT_TRUE(readBack.enabled);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_roundtrip_write_and_read_json_object);
    RUN_TEST(test_roundtrip_write_and_read_typed_config);
    return UNITY_END();
}