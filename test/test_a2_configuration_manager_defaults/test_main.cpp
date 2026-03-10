#include <fstream>
#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::Test::HostFsFixture;

namespace
{

struct DeviceConfig
{
    std::string name;
    bool enabled = false;

    [[nodiscard]] static DeviceConfig fromJsonObject(const JsonObjectConst& json)
    {
        DeviceConfig config;
        config.name = json["name"] | "fallback";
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

void test_missing_typed_config_returns_default_value()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    const DeviceConfig fallback{"fallback", true};
    const DeviceConfig readBack = manager.read("missing", fallback);

    TEST_ASSERT_EQUAL_STRING("fallback", readBack.name.c_str());
    TEST_ASSERT_TRUE(readBack.enabled);
}

void test_invalid_json_returns_empty_object()
{
    HostFsFixture fixture;
    std::filesystem::create_directories(fixture.rootPath() / "config");
    std::ofstream invalidFile(fixture.rootPath() / "config" / "device.json", std::ios::binary | std::ios::trunc);
    invalidFile << "{invalid-json";
    invalidFile.close();

    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    JsonObject readBack = manager.read("device");
    TEST_ASSERT_TRUE(readBack.isNull() || readBack.size() == 0);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_missing_typed_config_returns_default_value);
    RUN_TEST(test_invalid_json_returns_empty_object);
    return UNITY_END();
}