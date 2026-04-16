#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "RenderingConfigs.h"
#include "DebugOnlyOutput.h"
#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/platform/arduino/ClockedOutput.h"
#include "modules/outputs/firmware/platform/arduino/LightOutput.h"
#include "modules/outputs/firmware/platform/arduino/OneWireOutput.h"
#include "render/OutputFactory.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const JsonVariantConst source)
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

JsonDocument roundTripMsgPack(const JsonDocument& document)
{
    const std::size_t size = measureMsgPack(document);
    std::vector<uint8_t> payload(size);
    const std::size_t written = serializeMsgPack(document, payload.data(), payload.size());
    TEST_ASSERT_EQUAL_UINT32(payload.size(), written);

    JsonDocument decoded;
    const DeserializationError error = deserializeMsgPack(decoded, payload.data(), payload.size());
    TEST_ASSERT_TRUE(!error);
    return decoded;
}

template <typename Target, typename Spec> lumalink::json::expected<Target> deserializeExpectingResult(const JsonVariantConst source)
{
    return lumalink::json::deserialize<Target, Spec>(source);
}

template <typename Spec, typename Source> lumalink::json::expected_void serializeExpectingResult(const Source& value)
{
    JsonDocument document;
    return lumalink::json::serialize<Spec>(value, document);
}

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_rendering_config_specs_round_trip_compact_documents()
{
    lumalink::SegmentConfig segmentConfig;
    segmentConfig.segments.push_back({"Main Segment", "seg-main", true, {{"out-1", 0, 60}, {"out-2", 10, 25}}});

    JsonDocument segmentJson = serializeOrFail<lumalink::SegmentConfigDocumentSpec>(segmentConfig);
    JsonDocument segmentRoundTrip = roundTripMsgPack(segmentJson);
    const auto decodedSegments = deserializeOrFail<lumalink::SegmentConfig, lumalink::SegmentConfigDocumentSpec>(
        segmentRoundTrip.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedSegments == segmentConfig);

    lumalink::RenderStateConfig renderState;
    lumalink::SegmentRenderStateConfig segmentState;
    segmentState.segmentKey = "seg-main";
    segmentState.enabled = true;
    segmentState.renderMode = lumalink::SegmentRenderMode::Effect;
    segmentState.paletteSource = "lw.rainbow";
    segmentState.paletteParameters = {{"density", lumalink::render::EffectParameterValue{int32_t{4}}}};
    lumalink::RenderEffectStageConfig effectStage;
    effectStage.effectId = "wave";
    effectStage.parameters.to<JsonObject>()["scrollDurationSeconds"] = 1.5F;
    effectStage.enabled = true;
    segmentState.effectStages = {effectStage};
    renderState.segments.push_back(segmentState);

    JsonDocument renderStateJson = serializeOrFail<lumalink::RenderStateConfigDocumentSpec>(renderState);
    JsonDocument renderStateRoundTrip = roundTripMsgPack(renderStateJson);
    const auto decodedRenderState =
        deserializeOrFail<lumalink::RenderStateConfig, lumalink::RenderStateConfigDocumentSpec>(
            renderStateRoundTrip.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedRenderState == renderState);
}

void test_segment_definition_spec_rejects_invalid_payload_shape_on_decode()
{
    JsonDocument emptyKeyDocument;
    deserializeJson(emptyKeyDocument,
                    R"({"title":"Main","key":"","curated":true,"runs":[{"outputKey":"out-1","physicalStart":0,"physicalLength":10}]})");
    const auto emptyKey = deserializeExpectingResult<lumalink::SegmentDefinitionConfig, lumalink::SegmentDefinitionConfigSpec>(
        emptyKeyDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptyKey.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptyKey.error().code));

    JsonDocument zeroLengthDocument;
    deserializeJson(zeroLengthDocument,
                    R"({"title":"Main","key":"seg-main","curated":true,"runs":[{"outputKey":"out-1","physicalStart":0,"physicalLength":0}]})");
    const auto zeroLength =
        deserializeExpectingResult<lumalink::SegmentDefinitionConfig, lumalink::SegmentDefinitionConfigSpec>(
            zeroLengthDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(zeroLength.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::value_out_of_range),
                      static_cast<int>(zeroLength.error().code));

    JsonDocument overlapDocument;
    deserializeJson(overlapDocument,
                    R"({"title":"Main","key":"seg-main","curated":true,"runs":[{"outputKey":"out-1","physicalStart":0,"physicalLength":10},{"outputKey":"out-1","physicalStart":5,"physicalLength":5}]})");
    const auto overlap = deserializeExpectingResult<lumalink::SegmentDefinitionConfig, lumalink::SegmentDefinitionConfigSpec>(
        overlapDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(overlap.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(overlap.error().code));

    JsonDocument invalidOutputKeyDocument;
    deserializeJson(invalidOutputKeyDocument,
                    R"({"title":"Main","key":"seg-main","curated":true,"runs":[{"outputKey":"Bad Key","physicalStart":0,"physicalLength":10}]})");
    const auto invalidOutputKey =
        deserializeExpectingResult<lumalink::SegmentDefinitionConfig, lumalink::SegmentDefinitionConfigSpec>(
            invalidOutputKeyDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(invalidOutputKey.has_value());
}

void test_segment_definition_spec_rejects_invalid_models_on_encode()
{
    lumalink::SegmentDefinitionConfig emptyTitle;
    emptyTitle.title = "";
    emptyTitle.key = "seg-main";
    emptyTitle.curated = true;
    emptyTitle.runs = {{"out-1", 0, 10}};

    const auto emptyTitleEncoded = serializeExpectingResult<lumalink::SegmentDefinitionConfigSpec>(emptyTitle);
    TEST_ASSERT_FALSE(emptyTitleEncoded.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptyTitleEncoded.error().code));

    lumalink::SegmentDefinitionConfig overlap;
    overlap.title = "Main";
    overlap.key = "seg-main";
    overlap.curated = true;
    overlap.runs = {{"out-1", 0, 10}, {"out-1", 5, 5}};

    const auto overlapEncoded = serializeExpectingResult<lumalink::SegmentDefinitionConfigSpec>(overlap);
    TEST_ASSERT_FALSE(overlapEncoded.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(overlapEncoded.error().code));

    lumalink::SegmentDefinitionConfig invalidKey;
    invalidKey.title = "Main";
    invalidKey.key = "Bad Key";
    invalidKey.curated = true;
    invalidKey.runs = {{"out_1", 0, 10}};

    const auto invalidKeyEncoded = serializeExpectingResult<lumalink::SegmentDefinitionConfigSpec>(invalidKey);
    TEST_ASSERT_FALSE(invalidKeyEncoded.has_value());
}

void test_output_config_family_specs_round_trip_real_owner_or_projection_models()
{
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    lumalink::OutputDefinition debugDefinition;
    debugDefinition.info.type = "debug-only";

    JsonDocument debugConfig;
    debugConfig["logPrefix"] = "dbg";
    auto decodedDebug = debugDescriptor.decode(debugDefinition, debugConfig.as<JsonObjectConst>());
    TEST_ASSERT_TRUE(decodedDebug.has_value());

    JsonDocument encodedDebug;
    TEST_ASSERT_TRUE(debugDescriptor.encode(decodedDebug.value(), encodedDebug).has_value());
    TEST_ASSERT_EQUAL_STRING("dbg", encodedDebug["logPrefix"] | "");

    lumalink::Ws2812xOutputTypeDescriptor oneWireDescriptor;
    lumalink::OutputDefinition oneWireDefinition;
    oneWireDefinition.info.type = "Ws2812x";

    JsonDocument oneWireConfig;
    oneWireConfig["pin"] = 2;
    oneWireConfig["colorOrder"] = "grb";
    auto decodedOneWire = oneWireDescriptor.decode(oneWireDefinition, oneWireConfig.as<JsonObjectConst>());
    TEST_ASSERT_TRUE(decodedOneWire.has_value());

    const auto* oneWireVariant = std::any_cast<lumalink::OneWireOutputVariant>(&decodedOneWire.value());
    TEST_ASSERT_NOT_NULL(oneWireVariant);
    TEST_ASSERT_TRUE(oneWireVariant->colorOrder.has_value());
    TEST_ASSERT_EQUAL_STRING("GRB", oneWireVariant->colorOrder->c_str());

    JsonDocument invalidOneWireConfig;
    invalidOneWireConfig["pin"] = 2;
    invalidOneWireConfig["colorOrder"] = "bad";
    TEST_ASSERT_FALSE(oneWireDescriptor.decode(oneWireDefinition, invalidOneWireConfig.as<JsonObjectConst>()).has_value());

    lumalink::DotStarOutputTypeDescriptor clockedDescriptor;
    lumalink::ClockedOutputVariant clockedVariant;
    clockedVariant.clockPin = 18;
    clockedVariant.dataPin = 19;
    clockedVariant.pioUnit = 1;
    clockedVariant.frequencyKHz = 4000;
    clockedVariant.invertedOutput = false;
    clockedVariant.colorOrder = "BGR";

    lumalink::OutputDefinition clockedDefinition;
    clockedDefinition.key = "dotstar-1";
    clockedDefinition.info.length = 8;
    clockedDefinition.info.type = "DotStar";
    clockedDefinition.variant = clockedVariant;

    std::unique_ptr<lw::IPixelBus<lw::Color>> clockedBus = clockedDescriptor.build(clockedDefinition);
    TEST_ASSERT_NOT_NULL(clockedBus.get());

    lumalink::PwmLightOutputTypeDescriptor lightDescriptor;
    lumalink::PwmLightOutputVariant lightVariant;
    lightVariant.r = 5;
    lightVariant.g = 6;
    lightVariant.b = 7;

    lumalink::OutputDefinition lightDefinition;
    lightDefinition.key = "lamp-1";
    lightDefinition.info.type = "pwm";
    lightDefinition.variant = lightVariant;

    std::unique_ptr<lw::IPixelBus<lw::Color>> lightBus = lightDescriptor.build(lightDefinition);
    TEST_ASSERT_NOT_NULL(lightBus.get());
}

void test_output_definition_documents_round_trip_through_registered_descriptors()
{
    lumalink::OutputFactory factory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    lumalink::Ws2812xOutputTypeDescriptor oneWireDescriptor;
    TEST_ASSERT_TRUE(factory.registerOutputType(debugDescriptor));
    TEST_ASSERT_TRUE(factory.registerOutputType(oneWireDescriptor));

    lumalink::DebugOnlyOutputVariant debugVariant;
    debugVariant.log_prefix = "dbg";

    lumalink::OutputDefinition debugDefinition;
    debugDefinition.key = "debug-1";
    debugDefinition.info.title = std::string("Debug");
    debugDefinition.info.enabled = true;
    debugDefinition.info.length = 16;
    debugDefinition.info.type = "debug-only";
    debugDefinition.variant = debugVariant;

    JsonDocument debugDocument = serializeOrFail<lumalink::OutputDefinitionSpec>(debugDefinition);
    auto decodedDebug = lumalink::json::deserialize<lumalink::OutputDefinition, lumalink::OutputDefinitionSpec>(
        debugDocument.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedDebug.has_value());
    TEST_ASSERT_EQUAL_STRING("debug-only", decodedDebug->info.type.c_str());
    TEST_ASSERT_EQUAL_STRING("dbg", decodedDebug->tryAs<lumalink::DebugOnlyOutputVariant>()->log_prefix->c_str());

    lumalink::OneWireOutputVariant oneWireVariant;
    oneWireVariant.pin = 4;
    oneWireVariant.colorOrder = "grbw";
    oneWireVariant.pioUnit = 1;
    oneWireVariant.frequencyKHz = 800;

    lumalink::OutputDefinition oneWireDefinition;
    oneWireDefinition.key = "strip-1";
    oneWireDefinition.info.length = 30;
    oneWireDefinition.info.type = "Ws2812x";
    oneWireDefinition.variant = oneWireVariant;

    JsonDocument oneWireDocument = serializeOrFail<lumalink::OutputDefinitionSpec>(oneWireDefinition);
    auto decodedOneWire = lumalink::json::deserialize<lumalink::OutputDefinition, lumalink::OutputDefinitionSpec>(
        oneWireDocument.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedOneWire.has_value());
    TEST_ASSERT_EQUAL_STRING("Ws2812x", decodedOneWire->info.type.c_str());
    TEST_ASSERT_EQUAL_STRING("GRBW",
                             decodedOneWire->tryAs<lumalink::OneWireOutputVariant>()->colorOrder->c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_rendering_config_specs_round_trip_compact_documents);
    RUN_TEST(test_segment_definition_spec_rejects_invalid_payload_shape_on_decode);
    RUN_TEST(test_segment_definition_spec_rejects_invalid_models_on_encode);
    RUN_TEST(test_output_config_family_specs_round_trip_real_owner_or_projection_models);
    RUN_TEST(test_output_definition_documents_round_trip_through_registered_descriptors);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase5_rendering_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}