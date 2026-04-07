#include "../support/include/ConsolidatedNativeSuite.h"

#include <ArduinoJson.h>
#include <fstream>
#include <span>
#include <string_view>
#include <vector>
#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using lumalink::ConfigurationManager;
using lumalink::test::HostFsFixture;

namespace
{

constexpr std::string_view DeviceDocumentKey = "device.json";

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

[[nodiscard]] JsonDocument readJsonDocument(ConfigurationManager& manager, const std::string_view documentKey)
{
    JsonDocument document;
    const lumalink::ConfigDocument stored = manager.readDocument(documentKey);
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

[[nodiscard]] DeviceConfig readDeviceConfig(ConfigurationManager& manager, const std::string_view documentKey,
                                            const DeviceConfig& fallback)
{
    const JsonDocument document = readJsonDocument(manager, documentKey);
    const JsonObjectConst json = document.as<JsonObjectConst>();
    if (json.isNull() || json.size() == 0)
    {
        return fallback;
    }

    return DeviceConfig::fromJsonObject(json);
}

} // namespace

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_missing_document_returns_default_value_from_owner_codec()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    const DeviceConfig fallback{"fallback", true};
    const DeviceConfig readBack = readDeviceConfig(manager, "missing.json", fallback);

    TEST_ASSERT_EQUAL_STRING("fallback", readBack.name.c_str());
    TEST_ASSERT_TRUE(readBack.enabled);
}

void test_invalid_json_returns_empty_document_from_owner_codec()
{
    HostFsFixture fixture;
    TEST_ASSERT_TRUE(fixture.filesystem().mkdir(fixture.configRoot()));
    const std::string path = fixture.configRoot() + "/" + std::string(DeviceDocumentKey);
    lumalink::platform::filesystem::FileHandle invalidFile =
        fixture.filesystem().open(path, lumalink::platform::filesystem::FileOpenMode::Write);
    TEST_ASSERT_NOT_NULL(invalidFile.get());
    static constexpr std::string_view InvalidJson = "{invalid-json";
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(InvalidJson.size()),
                             static_cast<uint32_t>(invalidFile->write(InvalidJson)));
    invalidFile->close();

    ConfigurationManager manager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(manager.begin());

    const JsonDocument document = readJsonDocument(manager, DeviceDocumentKey);
    const JsonObjectConst readBack = document.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(readBack.isNull() || readBack.size() == 0);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_missing_document_returns_default_value_from_owner_codec);
    RUN_TEST(test_invalid_json_returns_empty_document_from_owner_codec);
    return UNITY_END();
}

int run_test_a2_configuration_manager_defaults()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}