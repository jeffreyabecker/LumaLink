#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <vector>

#include <json.h>

#include "config/RenderingConfigJsonSpecs.h"
#include "modules/http/firmware/HttpRenderingJsonSpecs.h"
#include "modules/outputs/firmware/OutputConfigJsonSpecs.h"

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
    segmentState.effectStages = {{"wave", {{"speed", lumalink::render::EffectParameterValue{float{1.5F}}}}, true}};
    renderState.segments.push_back(segmentState);

    JsonDocument renderStateJson = serializeOrFail<lumalink::RenderStateConfigDocumentSpec>(renderState);
    JsonDocument renderStateRoundTrip = roundTripMsgPack(renderStateJson);
    const auto decodedRenderState =
        deserializeOrFail<lumalink::RenderStateConfig, lumalink::RenderStateConfigDocumentSpec>(
            renderStateRoundTrip.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedRenderState == renderState);
}

void test_output_config_family_specs_round_trip_real_owner_or_projection_models()
{
    lumalink::DebugOnlyOutputTypeDescriptorDetail::DebugOnlyStripConfig debugOnly;
    debugOnly.type = "debug-only";
    debugOnly.key = "debug-1";
    debugOnly.length = 48;

    JsonDocument debugJson = serializeOrFail<lumalink::output_config_json::DebugOnlyStripConfigSpec>(debugOnly);
    const auto decodedDebug =
        deserializeOrFail<lumalink::DebugOnlyOutputTypeDescriptorDetail::DebugOnlyStripConfig,
                          lumalink::output_config_json::DebugOnlyStripConfigSpec>(debugJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedDebug == debugOnly);

    lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig oneWire;
    oneWire.type = "Ws2812x";
    oneWire.key = "strip-1";
    oneWire.length = 120;
    oneWire.invertedOutput = false;
    oneWire.colorOrder = "GRB";
    oneWire.protocolColorModel = "rgb";
    oneWire.idleHigh = false;
    oneWire.pins = {2};
    oneWire.pioUnit = 1;
    oneWire.frequencyKHz = 800;

    JsonDocument oneWireJson = serializeOrFail<lumalink::output_config_json::Ws2812xOutputConfigSpec>(oneWire);
    const auto decodedOneWire =
        deserializeOrFail<lumalink::ArduinoOutputTypeDescriptors::Detail::BuiltinStripConfig,
                          lumalink::output_config_json::Ws2812xOutputConfigSpec>(oneWireJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedOneWire == oneWire);

    lumalink::output_config_json::PwmLightConfigDocument pwm;
    pwm.driver = "pwm";
    pwm.key = "light-1";
    pwm.channels.r = 5;
    pwm.channels.g = 6;
    pwm.channels.b = 7;

    JsonDocument pwmJson = serializeOrFail<lumalink::output_config_json::PwmLightConfigSpec>(pwm);
    const auto decodedPwm =
        deserializeOrFail<lumalink::output_config_json::PwmLightConfigDocument,
                          lumalink::output_config_json::PwmLightConfigSpec>(pwmJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedPwm == pwm);
}

void test_rendering_http_projection_specs_round_trip_typed_and_any_fields()
{
    lumalink::http_rendering_json::SegmentsOverviewResponse overviewResponse;
    overviewResponse.schemaVersion = 1;
    overviewResponse.stateVersion = 5;
    overviewResponse.segments.push_back(lumalink::http_rendering_json::SegmentsOverviewItem{
        .segment =
            lumalink::SegmentDefinitionConfig{
                .title = "Segment Main",
                .key = "seg-main",
                .curated = false,
                .runs = {lumalink::SegmentRunConfig{.outputKey = "out0", .physicalStart = 0, .physicalLength = 8}}},
        .active = false});

    JsonDocument overviewJson =
        serializeOrFail<lumalink::http_rendering_json::SegmentsOverviewResponseSpec>(overviewResponse);
    const auto decodedOverview = deserializeOrFail<lumalink::http_rendering_json::SegmentsOverviewResponse,
                                                   lumalink::http_rendering_json::SegmentsOverviewResponseSpec>(
        overviewJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedOverview == overviewResponse);

    JsonDocument outputConfig;
    outputConfig["id"] = "debug-1";
    outputConfig["tp"] = "debug-only";
    outputConfig["len"] = 48;

    lumalink::http_rendering_json::OutputDefinitionView outputView;
    outputView.outputKey = "debug-1";
    outputView.title = "Debug Output";
    outputView.type = "debug-only";
    outputView.length = 48;
    outputView.config = outputConfig.as<JsonVariantConst>();

    JsonDocument outputJson = serializeOrFail<lumalink::http_rendering_json::OutputDefinitionSpec>(outputView);
    TEST_ASSERT_EQUAL_STRING("debug-only", outputJson["config"]["tp"] | "");

    JsonDocument outputSource;
    outputSource["outputKey"] = "debug-1";
    outputSource["title"] = "Debug Output";
    outputSource["type"] = "debug-only";
    outputSource["length"] = 48;
    outputSource["config"]["id"] = "debug-1";
    outputSource["config"]["tp"] = "debug-only";
    outputSource["config"]["len"] = 48;
    const auto decodedOutput =
        deserializeOrFail<lumalink::http_rendering_json::OutputDefinitionView,
                          lumalink::http_rendering_json::OutputDefinitionSpec>(outputSource.as<JsonVariantConst>());
    TEST_ASSERT_EQUAL_STRING("debug-only", decodedOutput.config["tp"] | "");

    JsonDocument schemaDoc;
    schemaDoc["type"] = "object";
    schemaDoc["properties"]["id"]["type"] = "string";

    lumalink::http_rendering_json::OutputCapability capability;
    capability.type = "Ws2812x";
    capability.description = "Built-in one-wire strip output";
    capability.configSchema = schemaDoc.as<JsonVariantConst>();
    capability.resourceHints = {"gpio-pin", "pio-unit"};

    lumalink::http_rendering_json::OutputCapabilitiesResponse capabilities;
    capabilities.schemaVersion = 1;
    capabilities.capabilityVersion = 1;
    capabilities.capabilities.push_back(capability);

    JsonDocument capabilitiesJson =
        serializeOrFail<lumalink::http_rendering_json::OutputCapabilitiesResponseSpec>(capabilities);
    TEST_ASSERT_EQUAL_STRING("object", capabilitiesJson["capabilities"][0]["configSchema"]["type"] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_rendering_config_specs_round_trip_compact_documents);
    RUN_TEST(test_output_config_family_specs_round_trip_real_owner_or_projection_models);
    RUN_TEST(test_rendering_http_projection_specs_round_trip_typed_and_any_fields);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase5_rendering_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}