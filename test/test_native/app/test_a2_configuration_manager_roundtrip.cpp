#include "ConsolidatedNativeSuite.h"

#include <tuple>
#include <vector>

#include <unity.h>

#include "ConfigurationManager.h"
#include "DeviceConfig.h"
#include "HostFsFixture.h"

using lumalink::StaticDeviceConfig;

namespace
{

struct ExampleConfigDocument
{
    int32_t revision = 0;
    std::string label;

    bool operator==(const ExampleConfigDocument& other) const = default;
};

using ExampleConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"revision", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"label", lumalink::json::spec::string<>>>;

void assertExampleConfigEquals(const std::optional<ExampleConfigDocument>& actual, const ExampleConfigDocument& expected)
{
    TEST_ASSERT_TRUE(actual.has_value());
    TEST_ASSERT_EQUAL_INT32(expected.revision, actual->revision);
    TEST_ASSERT_EQUAL_STRING(expected.label.c_str(), actual->label.c_str());
}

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

void test_typed_config_can_write_and_read_json_when_format_is_explicit()
{
    lumalink::test::HostFsFixture fixture;
    lumalink::ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::TypedConfigManager<ExampleConfigDocument, ExampleConfigDocumentSpec> config(
        configurationManager, lumalink::ConfigurationManager::DocumentFormat::Json);

    const ExampleConfigDocument expected{7, "alpha"};
    TEST_ASSERT_TRUE(config.write("typed/example", expected));
    TEST_ASSERT_TRUE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.msgpack"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example"));
    assertExampleConfigEquals(config.read("typed/example"), expected);
}

void test_typed_config_can_switch_formats_without_compile_time_flags()
{
    lumalink::test::HostFsFixture fixture;
    lumalink::ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::TypedConfigManager<ExampleConfigDocument, ExampleConfigDocumentSpec> jsonConfig(
        configurationManager, lumalink::ConfigurationManager::DocumentFormat::Json);
    lumalink::TypedConfigManager<ExampleConfigDocument, ExampleConfigDocumentSpec> messagePackConfig(
        configurationManager, lumalink::ConfigurationManager::DocumentFormat::MessagePack);

    const ExampleConfigDocument jsonValue{11, "json-first"};
    TEST_ASSERT_TRUE(jsonConfig.write("typed/example", jsonValue));
    assertExampleConfigEquals(messagePackConfig.read("typed/example"), jsonValue);

    const ExampleConfigDocument messagePackValue{23, "msgpack-second"};
    TEST_ASSERT_TRUE(messagePackConfig.write("typed/example", messagePackValue));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_TRUE(configurationManager.exists("typed/example.msgpack"));
    assertExampleConfigEquals(jsonConfig.read("typed/example"), messagePackValue);
}

void test_typed_config_remove_cleans_typed_alternate_and_legacy_paths()
{
    lumalink::test::HostFsFixture fixture;
    lumalink::ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    lumalink::TypedConfigManager<ExampleConfigDocument, ExampleConfigDocumentSpec> jsonConfig(
        configurationManager, lumalink::ConfigurationManager::DocumentFormat::Json);

    TEST_ASSERT_TRUE(jsonConfig.write("typed/example", {31, "cleanup"}));

    const std::vector<uint8_t> legacyPayload{'{', '}', '\n'};
    TEST_ASSERT_TRUE(configurationManager.writeDocument("typed/example.msgpack", legacyPayload));
    TEST_ASSERT_TRUE(configurationManager.writeDocument("typed/example", legacyPayload));

    TEST_ASSERT_TRUE(jsonConfig.remove("typed/example"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.msgpack"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example"));
}

} // namespace

template <> struct lumalink::json::traits::object_fields<ExampleConfigDocument>
{
    static constexpr auto members = std::make_tuple(&ExampleConfigDocument::revision, &ExampleConfigDocument::label);
};

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_static_device_config_uses_compile_time_values);
    RUN_TEST(test_typed_config_can_write_and_read_json_when_format_is_explicit);
    RUN_TEST(test_typed_config_can_switch_formats_without_compile_time_flags);
    RUN_TEST(test_typed_config_remove_cleans_typed_alternate_and_legacy_paths);
    return UNITY_END();
}

int run_test_a2_configuration_manager_roundtrip()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}