#include <unity.h>

#include <span>

#include "config/DeviceConfig.h"
#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigDocument;
using PicoLED::ConfigurationManager;
using PicoLED::StaticDeviceConfig;
using PicoLED::Test::HostFsFixture;

namespace
{

struct SerializableDeviceConfig
{
    std::string name = "picoled";
    std::string version = ProjectVersion;

    [[nodiscard]] static SerializableDeviceConfig fromJsonObject(const JsonObjectConst& json)
    {
        SerializableDeviceConfig config;
        config.name = json["name"] | "picoled";
        config.version = json["version"] | ProjectVersion;
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        static JsonDocument document;
        document.clear();
        JsonObject json = document.to<JsonObject>();
        json["name"] = name.c_str();
        json["version"] = version.c_str();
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

void test_static_device_config_uses_compile_time_values()
{
    TEST_ASSERT_EQUAL_STRING(DeviceName, StaticDeviceConfig.name.c_str());
    TEST_ASSERT_EQUAL_STRING(DeviceVersion, StaticDeviceConfig.version.c_str());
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

    SerializableDeviceConfig written;
    written.name = "beta";
    written.version = "1.2.3";

    TEST_ASSERT_TRUE(manager.write("device", written));

    SerializableDeviceConfig fallback;
    fallback.name = "fallback";
    fallback.version = "9.9.9";
    const SerializableDeviceConfig readBack = manager.read("device", fallback);
    TEST_ASSERT_EQUAL_STRING("beta", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("1.2.3", readBack.version.c_str());
}

void test_roundtrip_read_typed_config_uses_default_constructed_fallback()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    const SerializableDeviceConfig missingConfig = manager.read<SerializableDeviceConfig>("device");
    TEST_ASSERT_EQUAL_STRING("picoled", missingConfig.name.c_str());
    TEST_ASSERT_EQUAL_STRING(ProjectVersion, missingConfig.version.c_str());

    SerializableDeviceConfig written;
    written.name = "gamma";
    written.version = "2.0.0";
    TEST_ASSERT_TRUE(manager.write("device", written));

    const SerializableDeviceConfig readBack = manager.read<SerializableDeviceConfig>("device");
    TEST_ASSERT_EQUAL_STRING("gamma", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("2.0.0", readBack.version.c_str());
}

void test_roundtrip_write_and_read_raw_document()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    const std::vector<uint8_t> written{0xDE, 0xAD, 0xBE, 0xEF};
    TEST_ASSERT_TRUE(manager.writeDocument("device.msgpack", std::span<const uint8_t>(written.data(), written.size())));

    const ConfigDocument readBack = manager.readDocument("device.msgpack");
    TEST_ASSERT_TRUE(readBack.exists);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(written.size()), static_cast<uint32_t>(readBack.content.size()));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(written.data(), readBack.content.data(), written.size());
}

void test_remove_document_deletes_existing_payload()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    const std::vector<uint8_t> written{0x01, 0x02, 0x03};
    TEST_ASSERT_TRUE(manager.writeDocument("device.msgpack", std::span<const uint8_t>(written.data(), written.size())));
    TEST_ASSERT_TRUE(manager.removeDocument("device.msgpack"));

    const ConfigDocument readBack = manager.readDocument("device.msgpack");
    TEST_ASSERT_FALSE(readBack.exists);
    TEST_ASSERT_TRUE(readBack.content.empty());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_static_device_config_uses_compile_time_values);
    RUN_TEST(test_roundtrip_write_and_read_json_object);
    RUN_TEST(test_roundtrip_write_and_read_typed_config);
    RUN_TEST(test_roundtrip_read_typed_config_uses_default_constructed_fallback);
    RUN_TEST(test_roundtrip_write_and_read_raw_document);
    RUN_TEST(test_remove_document_deletes_existing_payload);
    return UNITY_END();
}