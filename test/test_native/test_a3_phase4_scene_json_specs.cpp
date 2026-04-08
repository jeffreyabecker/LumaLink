#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <json.h>

#include "kernel/SceneJsonSpecs.h"
#include "modules/http/firmware/HttpSceneJsonSpecs.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const std::string_view source)
{
    const auto decoded = lumalink::json::deserialize<Target, Spec>(source);
    TEST_ASSERT_TRUE(decoded.has_value());
    return *decoded;
}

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

void test_scene_definition_document_spec_round_trips_full_owner_record()
{
    lumalink::SceneDefinitionRecord record;
    record.schemaVersion = 1;
    record.kind = "scene-definition";
    record.id = "kinetic-wave";
    record.displayName = "Kinetic Wave";
    record.description = "Applies a waveform-controlled scene.";
    record.tags = {"motion", "wave"};
    record.version = 4;

    lumalink::SceneAbstractParameterDescriptor waveform;
    waveform.id = "waveform";
    waveform.displayName = "Waveform";
    waveform.type = lumalink::SceneAbstractParameterType::Lookup;
    waveform.defaultChoice = 1;
    waveform.builtInType = std::string("waveform");
    waveform.icon = std::string("wave");
    record.abstractParameters.push_back(waveform);

    lumalink::SceneStageRecord stage;
    stage.stageIndex = 0;
    stage.effectId = "sweep";
    stage.parameters.push_back({"speed", lumalink::SceneStageParameterValue{lumalink::SceneScalarValue{int32_t{3}}}});
    stage.parameters.push_back(
        {"phase", lumalink::SceneStageParameterValue{lumalink::SceneExpressionValue{"tick * 2"}}});
    stage.parameters.push_back({"mode", lumalink::SceneStageParameterValue{lumalink::SceneReferenceValue{"waveform"}}});
    record.stages.push_back(stage);

    JsonDocument encoded = serializeOrFail<lumalink::SceneDefinitionDocumentSpec>(record);
    JsonDocument roundTrip = roundTripMsgPack(encoded);
    const auto decoded = deserializeOrFail<lumalink::SceneDefinitionRecord, lumalink::SceneDefinitionDocumentSpec>(
        roundTrip.as<JsonVariantConst>());

    TEST_ASSERT_TRUE(decoded == record);
}

void test_scene_http_specs_round_trip_library_apply_and_lookup_shapes()
{
    lumalink::SceneApplyRequest applyRequest;
    applyRequest.sceneId = "kinetic-wave";
    applyRequest.segmentKeys = {"seg-a", "seg-b"};
    applyRequest.abstractParameters = {
        {"speed", lumalink::SceneAbstractParameterInputValue{int32_t{5}}},
        {"enabled", lumalink::SceneAbstractParameterInputValue{true}},
        {"mode", lumalink::SceneAbstractParameterInputValue{std::string("triangle")}},
    };

    JsonDocument applyJson = serializeOrFail<lumalink::http_scene_json::SceneApplyRequestSpec>(applyRequest);
    const auto decodedApply =
        deserializeOrFail<lumalink::SceneApplyRequest, lumalink::http_scene_json::SceneApplyRequestSpec>(
            applyJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedApply == applyRequest);

    lumalink::http_scene_json::SceneBuiltInLookupListResponse lookupResponse;
    lookupResponse.schemaVersion = 1;
    lookupResponse.stateVersion = 9;
    lookupResponse.builtInLookups = {
        {"waveform", {{"Sine", std::string("sine")}, {"Triangle", std::string("triangle")}}},
    };

    JsonDocument lookupJson =
        serializeOrFail<lumalink::http_scene_json::SceneBuiltInLookupListResponseSpec>(lookupResponse);
    const auto decodedLookup = deserializeOrFail<lumalink::http_scene_json::SceneBuiltInLookupListResponse,
                                                 lumalink::http_scene_json::SceneBuiltInLookupListResponseSpec>(
        lookupJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedLookup == lookupResponse);

    lumalink::http_scene_json::HomepageSceneCurationResponse homepageResponse;
    homepageResponse.schemaVersion = 1;
    homepageResponse.stateVersion = 11;
    homepageResponse.sceneIds = {"kinetic-wave", "ambient-rise"};

    JsonDocument homepageJson =
        serializeOrFail<lumalink::http_scene_json::HomepageSceneCurationResponseSpec>(homepageResponse);
    const auto decodedHomepage = deserializeOrFail<lumalink::http_scene_json::HomepageSceneCurationResponse,
                                                   lumalink::http_scene_json::HomepageSceneCurationResponseSpec>(
        homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepageResponse);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_definition_document_spec_round_trips_full_owner_record);
    RUN_TEST(test_scene_http_specs_round_trip_library_apply_and_lookup_shapes);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase4_scene_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}