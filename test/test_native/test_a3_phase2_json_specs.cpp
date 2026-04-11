#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>

#include <LumaLinkJson.h>

#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/DebugOnlyOutput.h"
#include "modules/outputs/firmware/platform/arduino/OneWireOutput.h"
#include "render/OutputFactory.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const std::string_view source)
{
    const auto decoded = lumalink::json::deserialize<Target, Spec>(source);
    TEST_ASSERT_TRUE(decoded.has_value());
    return *decoded;
}

template <typename Spec, typename Source> JsonDocument serializeOrFail(const Source& value)
{
    JsonDocument document;
    const auto result = lumalink::json::serialize<Spec>(value, document);
    TEST_ASSERT_TRUE(result.has_value());
    return document;
}

template <typename Spec> JsonDocument generateSchemaOrFail()
{
    JsonDocument document;
    const auto result = lumalink::json::generate_schema<Spec>(document);
    TEST_ASSERT_TRUE(result.has_value());
    return document;
}

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_output_definition_spec_decodes_registered_descriptor_payload()
{
    lumalink::OutputFactory factory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    TEST_ASSERT_TRUE(factory.registerOutputType(debugDescriptor));

    JsonDocument document;
    deserializeJson(document,
                    R"({"key":"debug-1","info":{"title":"Debug","enabled":true,"length":16,"type":"debug-only"},"logPrefix":"dbg"})");

    const auto decoded =
        lumalink::json::deserialize<lumalink::OutputDefinition, lumalink::OutputDefinitionSpec>(
            document.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decoded.has_value());
    TEST_ASSERT_EQUAL_STRING("debug-1", decoded->key.c_str());
    TEST_ASSERT_TRUE(decoded->info.title.has_value());
    TEST_ASSERT_EQUAL_STRING("Debug", decoded->info.title->c_str());
    TEST_ASSERT_TRUE(decoded->info.enabled);
    TEST_ASSERT_EQUAL_UINT32(16, decoded->info.length);
    TEST_ASSERT_EQUAL_STRING("debug-only", decoded->info.type.c_str());

    const auto* variant = decoded->tryAs<lumalink::DebugOnlyOutputVariant>();
    TEST_ASSERT_NOT_NULL(variant);
    TEST_ASSERT_TRUE(variant->log_prefix.has_value());
    TEST_ASSERT_EQUAL_STRING("dbg", variant->log_prefix->c_str());
}

void test_output_definition_spec_rejects_unknown_descriptor_types()
{
    lumalink::OutputFactory factory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    TEST_ASSERT_TRUE(factory.registerOutputType(debugDescriptor));

    JsonDocument document;
    deserializeJson(document, R"({"key":"unknown-1","info":{"enabled":true,"length":1,"type":"not-registered"}})");

    const auto decoded =
        lumalink::json::deserialize<lumalink::OutputDefinition, lumalink::OutputDefinitionSpec>(
            document.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(decoded.has_value());
}

void test_output_definition_spec_encodes_registered_descriptor_payload()
{
    lumalink::OutputFactory factory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    TEST_ASSERT_TRUE(factory.registerOutputType(debugDescriptor));

    lumalink::DebugOnlyOutputVariant payload;
    payload.log_prefix = "dbg";

    lumalink::OutputDefinition definition;
    definition.key = "debug-1";
    definition.info.title = std::string("Debug");
    definition.info.enabled = true;
    definition.info.length = 12;
    definition.info.type = "debug-only";
    definition.variant = payload;

    JsonDocument encoded = serializeOrFail<lumalink::OutputDefinitionSpec>(definition);
    TEST_ASSERT_EQUAL_STRING("debug-1", encoded["key"] | "");
    TEST_ASSERT_EQUAL_STRING("Debug", encoded["info"]["title"] | "");
    TEST_ASSERT_TRUE(encoded["info"]["enabled"] | false);
    TEST_ASSERT_EQUAL_UINT32(12, encoded["info"]["length"] | 0U);
    TEST_ASSERT_EQUAL_STRING("debug-only", encoded["info"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("dbg", encoded["logPrefix"] | "");
}

void test_output_definition_spec_emits_schema_for_bound_descriptors()
{
    lumalink::OutputFactory factory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    lumalink::Ws2812xOutputTypeDescriptor wsDescriptor;
    TEST_ASSERT_TRUE(factory.registerOutputType(debugDescriptor));
    TEST_ASSERT_TRUE(factory.registerOutputType(wsDescriptor));

    JsonDocument schema = generateSchemaOrFail<lumalink::OutputDefinitionSpec>();
    TEST_ASSERT_TRUE(schema["oneOf"].is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_UINT32(2, schema["oneOf"].size());
    TEST_ASSERT_EQUAL_STRING("object", schema["oneOf"][0]["type"] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_definition_spec_decodes_registered_descriptor_payload);
    RUN_TEST(test_output_definition_spec_rejects_unknown_descriptor_types);
    RUN_TEST(test_output_definition_spec_encodes_registered_descriptor_payload);
    RUN_TEST(test_output_definition_spec_emits_schema_for_bound_descriptors);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase2_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}