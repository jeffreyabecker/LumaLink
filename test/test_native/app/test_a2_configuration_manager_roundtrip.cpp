#include "ConsolidatedNativeSuite.h"

#include <tuple>
#include <vector>

#include <unity.h>

#include "ConfigurationManager.h"
#include "DeviceConfig.h"
#include <lumalink/platform/memory/MemoryFileAdapter.h>

using lumalink::StaticDeviceConfig;

namespace
{

struct ExampleConfigDocument
{
    int32_t revision = 0;
    std::string label;

    bool operator==(const ExampleConfigDocument& other) const = default;
};

using ExampleConfigDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"revision", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"label", lumalink::json::spec::string<>>>;

void assertExampleConfigEquals(const std::optional<ExampleConfigDocument>& actual,
                               const ExampleConfigDocument& expected)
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
    lumalink::platform::memory::MemoryFileSystem filesystem;
    lumalink::ConfigurationManager configurationManager(filesystem);

    const ExampleConfigDocument expected{7, "alpha"};
    TEST_ASSERT_TRUE((configurationManager.writeDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>(
        "typed/example.json", expected)));
    TEST_ASSERT_TRUE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.msgpack"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example"));
    assertExampleConfigEquals(
        configurationManager.readDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>("typed/example.json"),
        expected);
}

void test_typed_config_can_switch_formats_without_compile_time_flags()
{
    lumalink::platform::memory::MemoryFileSystem filesystem;
    lumalink::ConfigurationManager configurationManager(filesystem);

    const ExampleConfigDocument jsonValue{11, "json-first"};
    TEST_ASSERT_TRUE((configurationManager.writeDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>(
        "typed/example.json", jsonValue)));
    assertExampleConfigEquals(configurationManager.readDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>(
                                  "typed/example.msgpack"),
                              jsonValue);

    const ExampleConfigDocument messagePackValue{23, "msgpack-second"};
    TEST_ASSERT_TRUE((configurationManager.writeDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>(
        "typed/example.msgpack", messagePackValue)));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_TRUE(configurationManager.exists("typed/example.msgpack"));
    assertExampleConfigEquals(
        configurationManager.readDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>("typed/example.json"),
        messagePackValue);
}

void test_typed_config_remove_cleans_typed_alternate_and_legacy_paths()
{
    lumalink::platform::memory::MemoryFileSystem filesystem;
    lumalink::ConfigurationManager configurationManager(filesystem);

    TEST_ASSERT_TRUE((configurationManager.writeDocumentModel<ExampleConfigDocument, ExampleConfigDocumentSpec>(
        "typed/example.json", ExampleConfigDocument{31, "cleanup"})));

    const std::vector<uint8_t> legacyPayload{'{', '}', '\n'};
    TEST_ASSERT_TRUE(configurationManager.writeDocument("typed/example.msgpack", legacyPayload));
    TEST_ASSERT_TRUE(configurationManager.writeDocument("typed/example", legacyPayload));

    TEST_ASSERT_TRUE(configurationManager.removeDocumentModel("typed/example.json"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.json"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example.msgpack"));
    TEST_ASSERT_FALSE(configurationManager.exists("typed/example"));
}

} // namespace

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