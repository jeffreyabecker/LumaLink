#include "../support/include/ConsolidatedNativeSuite.h"

#include <ArduinoJson.h>
#include <unity.h>

#include <span>
#include <string_view>
#include <vector>

#include "config/DeviceConfig.h"
#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using lumalink::ConfigDocument;
using lumalink::ConfigurationManager;
using lumalink::StaticDeviceConfig;
using lumalink::test::HostFsFixture;

namespace
{

constexpr std::string_view DeviceDocumentKey = "device.json";

struct SerializableDeviceConfig
{
    std::string name = "lumalink";
    std::string version = ProjectVersion;

    [[nodiscard]] static SerializableDeviceConfig fromJsonObject(const JsonObjectConst& json)
    {
        SerializableDeviceConfig config;
        config.name = json["name"] | "lumalink";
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

[[nodiscard]] std::vector<uint8_t> encodeJsonDocument(const JsonDocument& document)
{
    const size_t contentSize = measureJson(document);
    std::vector<uint8_t> content(contentSize);
    if (contentSize == 0)
    {
        return content;
    }

    const size_t bytesWritten = serializeJson(document, content.data(), content.size());
    content.resize(bytesWritten);
    return content;
}

[[nodiscard]] bool writeJsonDocument(ConfigurationManager& manager, const std::string_view documentKey,
                                     const JsonDocument& document)
{
    const std::vector<uint8_t> content = encodeJsonDocument(document);
    return manager.writeDocument(documentKey, std::span<const uint8_t>(content.data(), content.size()));
}

[[nodiscard]] JsonDocument readJsonDocument(ConfigurationManager& manager, const std::string_view documentKey)
{
    JsonDocument document;
    const ConfigDocument stored = manager.readDocument(documentKey);
    if (!stored.exists || stored.content.empty())
    {
        return document;
    }

    const DeserializationError error = deserializeJson(document, stored.content.data(), stored.content.size());
    if (error)
    {
        document.clear();
    }

    return document;
}

[[nodiscard]] bool writeSerializableDeviceConfig(ConfigurationManager& manager, const SerializableDeviceConfig& config)
{
    JsonDocument document;
    document["name"] = config.name.c_str();
    document["version"] = config.version.c_str();
    return writeJsonDocument(manager, DeviceDocumentKey, document);
}

[[nodiscard]] SerializableDeviceConfig
readSerializableDeviceConfig(ConfigurationManager& manager,
                             const SerializableDeviceConfig& fallback = SerializableDeviceConfig{})
{
    const JsonDocument document = readJsonDocument(manager, DeviceDocumentKey);
    const JsonObjectConst json = document.as<JsonObjectConst>();
    if (json.isNull() || json.size() == 0)
    {
        return fallback;
    }

    return SerializableDeviceConfig::fromJsonObject(json);
}

} // namespace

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

void test_roundtrip_write_and_read_json_document_via_raw_document_api()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    JsonDocument doc;
    JsonObject written = doc.to<JsonObject>();
    written["name"] = "alpha";
    written["brightness"] = 42;

    TEST_ASSERT_TRUE(writeJsonDocument(manager, DeviceDocumentKey, doc));

    const JsonDocument readDocument = readJsonDocument(manager, DeviceDocumentKey);
    const JsonObjectConst readBack = readDocument.as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_STRING("alpha", readBack["name"] | "");
    TEST_ASSERT_EQUAL_UINT32(42, readBack["brightness"] | 0);
}

void test_roundtrip_write_and_read_typed_config_via_owner_codec()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    SerializableDeviceConfig written;
    written.name = "beta";
    written.version = "1.2.3";

    TEST_ASSERT_TRUE(writeSerializableDeviceConfig(manager, written));

    SerializableDeviceConfig fallback;
    fallback.name = "fallback";
    fallback.version = "9.9.9";
    const SerializableDeviceConfig readBack = readSerializableDeviceConfig(manager, fallback);
    TEST_ASSERT_EQUAL_STRING("beta", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("1.2.3", readBack.version.c_str());
}

void test_owner_codec_uses_default_constructed_fallback_for_missing_document()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    const SerializableDeviceConfig missingConfig = readSerializableDeviceConfig(manager);
    TEST_ASSERT_EQUAL_STRING("lumalink", missingConfig.name.c_str());
    TEST_ASSERT_EQUAL_STRING(ProjectVersion, missingConfig.version.c_str());

    SerializableDeviceConfig written;
    written.name = "gamma";
    written.version = "2.0.0";
    TEST_ASSERT_TRUE(writeSerializableDeviceConfig(manager, written));

    const SerializableDeviceConfig readBack = readSerializableDeviceConfig(manager);
    TEST_ASSERT_EQUAL_STRING("gamma", readBack.name.c_str());
    TEST_ASSERT_EQUAL_STRING("2.0.0", readBack.version.c_str());
}

void test_roundtrip_write_and_read_raw_document()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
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
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    const std::vector<uint8_t> written{0x01, 0x02, 0x03};
    TEST_ASSERT_TRUE(manager.writeDocument("device.msgpack", std::span<const uint8_t>(written.data(), written.size())));
    TEST_ASSERT_TRUE(manager.removeDocument("device.msgpack"));

    const ConfigDocument readBack = manager.readDocument("device.msgpack");
    TEST_ASSERT_FALSE(readBack.exists);
    TEST_ASSERT_TRUE(readBack.content.empty());
}

void test_write_document_creates_parent_directories_and_lists_nested_document_keys()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    const std::vector<uint8_t> firstPayload{0x01};
    const std::vector<uint8_t> secondPayload{0x02};
    TEST_ASSERT_TRUE(manager.writeDocument("preset-store/rooms/living/movie-night",
                                           std::span<const uint8_t>(firstPayload.data(), firstPayload.size())));
    TEST_ASSERT_TRUE(manager.writeDocument("preset-store/lab/workbench-test",
                                           std::span<const uint8_t>(secondPayload.data(), secondPayload.size())));

    const ConfigDocument nestedDocument = manager.readDocument("preset-store/rooms/living/movie-night");
    TEST_ASSERT_TRUE(nestedDocument.exists);
    TEST_ASSERT_EQUAL_UINT8(0x01, nestedDocument.content[0]);

    const std::vector<std::string> keys = manager.listDocuments("preset-store");
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(keys.size()));
    TEST_ASSERT_EQUAL_STRING("lab/workbench-test", keys[0].c_str());
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", keys[1].c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_static_device_config_uses_compile_time_values);
    RUN_TEST(test_roundtrip_write_and_read_json_document_via_raw_document_api);
    RUN_TEST(test_roundtrip_write_and_read_typed_config_via_owner_codec);
    RUN_TEST(test_owner_codec_uses_default_constructed_fallback_for_missing_document);
    RUN_TEST(test_roundtrip_write_and_read_raw_document);
    RUN_TEST(test_remove_document_deletes_existing_payload);
    RUN_TEST(test_write_document_creates_parent_directories_and_lists_nested_document_keys);
    return UNITY_END();
}

int run_test_a2_configuration_manager_roundtrip()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}