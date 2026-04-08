#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <variant>

#include <json.h>

#include "kernel/EffectRegistrationJsonSpecs.h"
#include "kernel/SceneJsonSpecs.h"
#include "module/OutputTypeDescriptorJsonSpecs.h"
#include "modules/http/firmware/HttpFoundationJsonSpecs.h"
#include "render/RenderStateTypesJsonSpecs.h"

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

void test_http_foundation_specs_round_trip_problem_and_envelopes()
{
    using lumalink::http_foundation_json::AcceptedEnvelope;
    using lumalink::http_foundation_json::AcceptedEnvelopeSpec;
    using lumalink::http_foundation_json::MutationEnvelope;
    using lumalink::http_foundation_json::MutationEnvelopeSpec;
    using lumalink::http_foundation_json::ProblemResponse;
    using lumalink::http_foundation_json::ProblemResponseSpec;

    const ProblemResponse problem =
        deserializeOrFail<ProblemResponse, ProblemResponseSpec>(R"({"code":"invalid_request","message":"Bad input"})");
    TEST_ASSERT_EQUAL_STRING("invalid_request", problem.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Bad input", problem.message.c_str());

    const AcceptedEnvelope accepted = deserializeOrFail<AcceptedEnvelope, AcceptedEnvelopeSpec>(
        R"({"schemaVersion":1,"outcome":"accepted","stateVersion":9})");
    TEST_ASSERT_EQUAL_UINT32(1, accepted.schemaVersion);
    TEST_ASSERT_EQUAL_STRING("accepted", accepted.outcome.c_str());
    TEST_ASSERT_TRUE(accepted.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(9, *accepted.stateVersion);
    TEST_ASSERT_FALSE(accepted.previousStateVersion.has_value());

    JsonDocument acceptedJson = serializeOrFail<AcceptedEnvelopeSpec>(AcceptedEnvelope{
        .schemaVersion = 1,
        .outcome = "accepted",
        .stateVersion = 12,
        .previousStateVersion = std::nullopt,
    });
    TEST_ASSERT_EQUAL_UINT32(1, acceptedJson["schemaVersion"] | 0U);
    TEST_ASSERT_EQUAL_STRING("accepted", acceptedJson["outcome"] | "");
    TEST_ASSERT_EQUAL_UINT32(12, acceptedJson["stateVersion"] | 0U);
    TEST_ASSERT_TRUE(acceptedJson["previousStateVersion"].isNull());

    const MutationEnvelope mutation = deserializeOrFail<MutationEnvelope, MutationEnvelopeSpec>(
        R"({"schemaVersion":1,"outcome":"applied","stateVersion":18,"previousStateVersion":17})");
    TEST_ASSERT_EQUAL_STRING("applied", mutation.outcome.c_str());
    TEST_ASSERT_EQUAL_UINT32(18, mutation.stateVersion);
    TEST_ASSERT_TRUE(mutation.previousStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(17, *mutation.previousStateVersion);
}

void test_http_foundation_specs_support_scalar_any_and_named_values()
{
    JsonDocument source;
    source["payload"]["nested"] = true;
    source["payload"]["count"] = 3;

    const auto scalar = lumalink::json::deserialize<JsonVariantConst, lumalink::http_foundation_json::ScalarValueSpec>(
        source["payload"].as<JsonVariantConst>());
    TEST_ASSERT_TRUE(scalar.has_value());
    TEST_ASSERT_TRUE((*scalar).is<JsonObjectConst>());
    TEST_ASSERT_TRUE((*scalar)["nested"] | false);
    TEST_ASSERT_EQUAL_INT(3, (*scalar)["count"] | 0);

    using NamedIntValue = lumalink::http_foundation_json::NamedValue<lumalink::render::EffectParameterValue>;
    const NamedIntValue named =
        deserializeOrFail<NamedIntValue, lumalink::NamedValueSpec>(R"({"id":"speed","value":42})");
    TEST_ASSERT_EQUAL_STRING("speed", named.id.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<int32_t>(named.value));
    TEST_ASSERT_EQUAL_INT32(42, std::get<int32_t>(named.value));

    JsonDocument namedJson = serializeOrFail<lumalink::NamedValueSpec>(NamedIntValue{
        .id = "enabled",
        .value = lumalink::render::EffectParameterValue{true},
    });
    TEST_ASSERT_EQUAL_STRING("enabled", namedJson["id"] | "");
    TEST_ASSERT_TRUE(namedJson["value"] | false);
}

void test_effect_phase1_specs_cover_enum_and_variant_shapes()
{
    const auto valueType =
        deserializeOrFail<lumalink::render::EffectParameterValueType, lumalink::render::EffectParameterValueTypeSpec>(
            R"("color")");
    TEST_ASSERT_TRUE(valueType == lumalink::render::EffectParameterValueType::Color);

    const auto controlType = deserializeOrFail<lumalink::render::EffectParameterControlType,
                                               lumalink::render::EffectParameterControlTypeSpec>(R"("slider")");
    TEST_ASSERT_TRUE(controlType == lumalink::render::EffectParameterControlType::Slider);

    const auto boolValue =
        deserializeOrFail<lumalink::render::EffectParameterValue, lumalink::render::EffectParameterValueSpec>("true");
    TEST_ASSERT_TRUE(std::holds_alternative<bool>(boolValue));
    TEST_ASSERT_TRUE(std::get<bool>(boolValue));

    const auto numericValue = deserializeOrFail<lumalink::render::EffectParameterNumericValue,
                                                lumalink::render::EffectParameterNumericValueSpec>("12.5");
    TEST_ASSERT_TRUE(std::holds_alternative<float>(numericValue));
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 12.5F, std::get<float>(numericValue));
}

void test_scene_phase1_specs_cover_enum_and_variant_shapes()
{
    const auto parameterType =
        deserializeOrFail<lumalink::SceneAbstractParameterType, lumalink::SceneAbstractParameterTypeSpec>(
            R"("Lookup")");
    TEST_ASSERT_TRUE(parameterType == lumalink::SceneAbstractParameterType::Lookup);

    const auto lookupValue =
        deserializeOrFail<lumalink::SceneLookupChoiceValue, lumalink::SceneLookupChoiceValueSpec>(R"("ocean")");
    TEST_ASSERT_TRUE(std::holds_alternative<std::string>(lookupValue));
    TEST_ASSERT_EQUAL_STRING("ocean", std::get<std::string>(lookupValue).c_str());

    const auto inputValue =
        deserializeOrFail<lumalink::SceneAbstractParameterInputValue, lumalink::SceneAbstractParameterInputValueSpec>(
            "false");
    TEST_ASSERT_TRUE(std::holds_alternative<bool>(inputValue));
    TEST_ASSERT_FALSE(std::get<bool>(inputValue));
}

void test_render_and_output_phase1_specs_cover_enum_shapes()
{
    const auto renderMode =
        deserializeOrFail<lumalink::SegmentRenderMode, lumalink::SegmentRenderModeSpec>(R"("external")");
    TEST_ASSERT_TRUE(renderMode == lumalink::SegmentRenderMode::External);

    const auto propertyKind =
        deserializeOrFail<lumalink::OutputTypePropertyKind, lumalink::OutputTypePropertyKindSpec>(R"("array")");
    TEST_ASSERT_TRUE(propertyKind == lumalink::OutputTypePropertyKind::Array);
}

void test_phase1_specs_generate_expected_schema_fragments()
{
    JsonDocument problemSchema = generateSchemaOrFail<lumalink::http_foundation_json::ProblemResponseSpec>();
    TEST_ASSERT_EQUAL_STRING("object", problemSchema["type"] | "");
    TEST_ASSERT_TRUE(problemSchema["properties"]["code"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(problemSchema["properties"]["message"].is<JsonObjectConst>());

    JsonDocument acceptedSchema = generateSchemaOrFail<lumalink::http_foundation_json::AcceptedEnvelopeSpec>();
    TEST_ASSERT_EQUAL_STRING("object", acceptedSchema["type"] | "");
    TEST_ASSERT_TRUE(acceptedSchema["required"].is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_STRING("schemaVersion", acceptedSchema["required"][0] | "");
    TEST_ASSERT_EQUAL_STRING("outcome", acceptedSchema["required"][1] | "");
    TEST_ASSERT_TRUE(acceptedSchema["properties"]["stateVersion"]["anyOf"].is<JsonArrayConst>());

    JsonDocument scalarSchema = generateSchemaOrFail<lumalink::http_foundation_json::ScalarValueSpec>();
    TEST_ASSERT_TRUE(scalarSchema.is<JsonObjectConst>());

    JsonDocument valueTypeSchema = generateSchemaOrFail<lumalink::render::EffectParameterValueTypeSpec>();
    TEST_ASSERT_EQUAL_STRING("string", valueTypeSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("integer", valueTypeSchema["enum"][0] | "");
    TEST_ASSERT_EQUAL_STRING("color", valueTypeSchema["enum"][4] | "");

    JsonDocument renderModeSchema = generateSchemaOrFail<lumalink::SegmentRenderModeSpec>();
    TEST_ASSERT_EQUAL_STRING("off", renderModeSchema["enum"][0] | "");
    TEST_ASSERT_EQUAL_STRING("external", renderModeSchema["enum"][2] | "");

    JsonDocument sceneInputSchema = generateSchemaOrFail<lumalink::SceneAbstractParameterInputValueSpec>();
    TEST_ASSERT_TRUE(sceneInputSchema["anyOf"].is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_UINT32(3, sceneInputSchema["anyOf"].size());

    JsonDocument outputPropertyKindSchema = generateSchemaOrFail<lumalink::OutputTypePropertyKindSpec>();
    TEST_ASSERT_EQUAL_STRING("boolean", outputPropertyKindSchema["enum"][0] | "");
    TEST_ASSERT_EQUAL_STRING("array", outputPropertyKindSchema["enum"][4] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_foundation_specs_round_trip_problem_and_envelopes);
    RUN_TEST(test_http_foundation_specs_support_scalar_any_and_named_values);
    RUN_TEST(test_effect_phase1_specs_cover_enum_and_variant_shapes);
    RUN_TEST(test_scene_phase1_specs_cover_enum_and_variant_shapes);
    RUN_TEST(test_render_and_output_phase1_specs_cover_enum_shapes);
    RUN_TEST(test_phase1_specs_generate_expected_schema_fragments);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase1_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}