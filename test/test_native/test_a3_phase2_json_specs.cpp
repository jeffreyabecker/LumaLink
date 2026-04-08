#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>

#include <LumaLinkJson.h>

#include "module/OutputTypeDescriptorJsonSpecs.h"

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

void test_output_type_property_metadata_spec_round_trips_owner_model()
{
    const auto property = deserializeOrFail<lumalink::OutputTypePropertyMetadata,
                                            lumalink::OutputTypePropertyMetadataSpec>(
        R"({"key":"pin","kind":"integer","required":true,"title":"Pin","description":"GPIO pin","minimum":0,"maximum":29,"enumValues":[],"constValue":"","schemaOverride":""})");

    TEST_ASSERT_EQUAL_STRING("pin", property.key.c_str());
    TEST_ASSERT_TRUE(property.kind == lumalink::OutputTypePropertyKind::Integer);
    TEST_ASSERT_TRUE(property.required);
    TEST_ASSERT_TRUE(property.title.has_value());
    TEST_ASSERT_EQUAL_STRING("Pin", property.title->c_str());
    TEST_ASSERT_TRUE(property.description.has_value());
    TEST_ASSERT_EQUAL_STRING("GPIO pin", property.description->c_str());
    TEST_ASSERT_TRUE(property.minimum.has_value());
    TEST_ASSERT_EQUAL_INT64(0, *property.minimum);
    TEST_ASSERT_TRUE(property.maximum.has_value());
    TEST_ASSERT_EQUAL_INT64(29, *property.maximum);
    TEST_ASSERT_TRUE(property.constValue.has_value());
    TEST_ASSERT_EQUAL_STRING("", property.constValue->c_str());
    TEST_ASSERT_TRUE(property.schemaOverride.has_value());
    TEST_ASSERT_EQUAL_STRING("", property.schemaOverride->c_str());

    JsonDocument encoded =
        serializeOrFail<lumalink::OutputTypePropertyMetadataSpec>(lumalink::OutputTypePropertyMetadata{
            .key = "type",
            .kind = lumalink::OutputTypePropertyKind::String,
            .required = true,
            .title = std::string("Type"),
            .description = std::string("Driver type"),
            .minimum = std::nullopt,
            .maximum = std::nullopt,
            .enumValues = {"debug-only", "Ws2812x"},
            .constValue = std::nullopt,
            .schemaOverride = std::nullopt,
        });

    TEST_ASSERT_EQUAL_STRING("type", encoded["key"] | "");
    TEST_ASSERT_EQUAL_STRING("string", encoded["kind"] | "");
    TEST_ASSERT_TRUE(encoded["required"] | false);
    TEST_ASSERT_EQUAL_STRING("debug-only", encoded["enumValues"][0] | "");
    TEST_ASSERT_EQUAL_STRING("Ws2812x", encoded["enumValues"][1] | "");
}

void test_output_type_metadata_spec_round_trips_owner_model()
{
    const auto metadata = deserializeOrFail<lumalink::OutputTypeMetadata, lumalink::OutputTypeMetadataSpec>(
        R"({"type":"debug-only","description":"Debug output","properties":[{"key":"pin","kind":"integer","required":true,"title":"Pin","description":"GPIO pin","minimum":0,"maximum":29,"enumValues":[],"constValue":"","schemaOverride":""}],"resourceHints":["pio","dma"]})");

    TEST_ASSERT_EQUAL_STRING("debug-only", metadata.type.c_str());
    TEST_ASSERT_EQUAL_STRING("Debug output", metadata.description.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, metadata.properties.size());
    TEST_ASSERT_EQUAL_STRING("pin", metadata.properties[0].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, metadata.resourceHints.size());
    TEST_ASSERT_EQUAL_STRING("pio", metadata.resourceHints[0].c_str());
}

void test_output_capability_spec_round_trips_transport_model_with_config_schema()
{
    JsonDocument decodedBacking;
    deserializeJson(
        decodedBacking,
        R"({"type":"debug-only","description":"Debug output","configSchema":{"type":"object","properties":{"pin":{"type":"integer"}}},"resourceHints":["pio"]})");

    const auto decoded = lumalink::json::deserialize<lumalink::OutputCapability, lumalink::OutputCapabilitySpec>(
        decodedBacking.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decoded.has_value());
    TEST_ASSERT_EQUAL_STRING("debug-only", decoded->type.c_str());
    TEST_ASSERT_EQUAL_STRING("Debug output", decoded->description.c_str());
    TEST_ASSERT_TRUE(decoded->configSchema.is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("object", decoded->configSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("integer", decoded->configSchema["properties"]["pin"]["type"] | "");
    TEST_ASSERT_EQUAL_UINT32(1, decoded->resourceHints.size());
    TEST_ASSERT_EQUAL_STRING("pio", decoded->resourceHints[0].c_str());

    JsonDocument configSchemaBacking;
    JsonObject configSchema = configSchemaBacking.to<JsonObject>();
    configSchema["type"] = "object";
    configSchema["description"] = "Capability schema";
    configSchema["properties"]["length"]["type"] = "integer";

    JsonDocument encoded = serializeOrFail<lumalink::OutputCapabilitySpec>(lumalink::OutputCapability{
        .type = "Ws2812x",
        .description = "LED strip",
        .configSchema = configSchemaBacking.as<JsonVariantConst>(),
        .resourceHints = {"pio", "timing"},
    });

    TEST_ASSERT_EQUAL_STRING("Ws2812x", encoded["type"] | "");
    TEST_ASSERT_EQUAL_STRING("LED strip", encoded["description"] | "");
    TEST_ASSERT_EQUAL_STRING("object", encoded["configSchema"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("integer", encoded["configSchema"]["properties"]["length"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("pio", encoded["resourceHints"][0] | "");
    TEST_ASSERT_EQUAL_STRING("timing", encoded["resourceHints"][1] | "");
}

void test_phase2_output_specs_generate_expected_schema_fragments()
{
    JsonDocument propertySchema = generateSchemaOrFail<lumalink::OutputTypePropertyMetadataSpec>();
    TEST_ASSERT_EQUAL_STRING("object", propertySchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("string", propertySchema["properties"]["key"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("string", propertySchema["properties"]["kind"]["type"] | "");
    TEST_ASSERT_TRUE(propertySchema["properties"]["enumValues"]["items"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("string", propertySchema["properties"]["enumValues"]["items"]["type"] | "");

    JsonDocument metadataSchema = generateSchemaOrFail<lumalink::OutputTypeMetadataSpec>();
    TEST_ASSERT_EQUAL_STRING("object", metadataSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("array", metadataSchema["properties"]["properties"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("array", metadataSchema["properties"]["resourceHints"]["type"] | "");

    JsonDocument capabilitySchema = generateSchemaOrFail<lumalink::OutputCapabilitySpec>();
    TEST_ASSERT_EQUAL_STRING("object", capabilitySchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("string", capabilitySchema["properties"]["type"]["type"] | "");
    TEST_ASSERT_TRUE(capabilitySchema["properties"]["configSchema"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("array", capabilitySchema["properties"]["resourceHints"]["type"] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_type_property_metadata_spec_round_trips_owner_model);
    RUN_TEST(test_output_type_metadata_spec_round_trips_owner_model);
    RUN_TEST(test_output_capability_spec_round_trips_transport_model_with_config_schema);
    RUN_TEST(test_phase2_output_specs_generate_expected_schema_fragments);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase2_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}