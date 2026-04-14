#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/api/SceneController.h"
#include "modules/effects_core/firmware/scenes/SceneJsonSpecs.h"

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

template <typename Target, typename Spec> lumalink::json::expected<Target> deserializeExpectingResult(const JsonVariantConst source)
{
    return lumalink::json::deserialize<Target, Spec>(source);
}

template <typename Spec, typename Source> lumalink::json::expected_void serializeExpectingResult(const Source& value)
{
    JsonDocument document;
    return lumalink::json::serialize<Spec>(value, document);
}

template <typename Spec> JsonDocument generateSchemaOrFail()
{
    JsonDocument document;
    const auto result = lumalink::json::generate_schema<Spec>(document);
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
    record.kind = "scene-definition";
    record.id = "kinetic-wave";
    record.displayName = "Kinetic Wave";
    record.description = "Applies a waveform-controlled scene.";
    record.tags = {"motion", "wave"};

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

void test_id_spec_rejects_invalid_identifier_shapes_and_projects_schema()
{
    JsonDocument uppercaseIdDocument;
    deserializeJson(uppercaseIdDocument,
                    R"({"kind":"scene-definition","id":"Bad Id","displayName":"Bad","description":"","tags":[],"abstractParameters":[],"stages":[]})");
    const auto uppercaseId =
        deserializeExpectingResult<lumalink::SceneDefinitionRecord, lumalink::SceneDefinitionDocumentSpec>(
            uppercaseIdDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(uppercaseId.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::pattern_mismatch),
                      static_cast<int>(uppercaseId.error().code));

    lumalink::SceneDefinitionRecord invalidRecord;
    invalidRecord.kind = "scene-definition";
    invalidRecord.id = "Bad Id";
    invalidRecord.displayName = "Bad";
    invalidRecord.description = "";
    invalidRecord.tags = {};
    invalidRecord.abstractParameters = {};
    invalidRecord.stages = {};
    const auto invalidEncoded = serializeExpectingResult<lumalink::SceneDefinitionDocumentSpec>(invalidRecord);
    TEST_ASSERT_FALSE(invalidEncoded.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::pattern_mismatch),
                      static_cast<int>(invalidEncoded.error().code));

    JsonDocument idSchema = generateSchemaOrFail<lumalink::IdSpec>();
    TEST_ASSERT_EQUAL_INT(1, idSchema["minLength"] | 0);
    TEST_ASSERT_EQUAL_STRING("^[a-z0-9]+(?:[-._][a-z0-9]+)*$", idSchema["pattern"] | "");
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

    JsonDocument applyJson = serializeOrFail<lumalink::SceneApplyRequestSpec>(applyRequest);
    const auto decodedApply = deserializeOrFail<lumalink::SceneApplyRequest, lumalink::SceneApplyRequestSpec>(
        applyJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedApply == applyRequest);

    std::vector<lumalink::SceneBuiltInLookupDefinition> lookupResponse = {
        {"waveform", {{"Sine", std::string("sine")}, {"Triangle", std::string("triangle")}}},
    };

    JsonDocument lookupJson = serializeOrFail<lumalink::SceneBuiltInLookupListSpec>(lookupResponse);
    const auto decodedLookup =
        deserializeOrFail<std::vector<lumalink::SceneBuiltInLookupDefinition>, lumalink::SceneBuiltInLookupListSpec>(
            lookupJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedLookup == lookupResponse);

    std::vector<std::string> homepageResponse = {"kinetic-wave", "ambient-rise"};

    JsonDocument homepageJson = serializeOrFail<lumalink::HomepageSceneCurationSpec>(homepageResponse);
    const auto decodedHomepage = deserializeOrFail<std::vector<std::string>, lumalink::HomepageSceneCurationSpec>(
        homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepageResponse);
}

void test_scene_http_request_specs_reject_invalid_payloads_on_decode_and_encode()
{
    JsonDocument emptySceneIdDocument;
    deserializeJson(emptySceneIdDocument, R"({"sceneId":"","segmentKeys":["seg-a"],"abstractParameters":[]})");
    const auto emptySceneId = deserializeExpectingResult<lumalink::SceneApplyRequest, lumalink::SceneApplyRequestSpec>(
        emptySceneIdDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptySceneId.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptySceneId.error().code));

    JsonDocument emptySegmentKeysDocument;
    deserializeJson(emptySegmentKeysDocument, R"({"sceneId":"kinetic-wave","segmentKeys":[],"abstractParameters":[]})");
    const auto emptySegmentKeys = deserializeExpectingResult<lumalink::SceneApplyRequest, lumalink::SceneApplyRequestSpec>(
        emptySegmentKeysDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptySegmentKeys.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::value_out_of_range),
                      static_cast<int>(emptySegmentKeys.error().code));

    JsonDocument emptySegmentEntryDocument;
    deserializeJson(emptySegmentEntryDocument,
                    R"({"sceneId":"kinetic-wave","segmentKeys":["seg-a",""],"abstractParameters":[]})");
    const auto emptySegmentEntry = deserializeExpectingResult<lumalink::SceneApplyRequest, lumalink::SceneApplyRequestSpec>(
        emptySegmentEntryDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptySegmentEntry.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptySegmentEntry.error().code));

    JsonDocument emptyParameterIdDocument;
    deserializeJson(emptyParameterIdDocument,
                    R"({"sceneId":"kinetic-wave","segmentKeys":["seg-a"],"abstractParameters":[{"id":"","value":1}]})");
    const auto emptyParameterId = deserializeExpectingResult<lumalink::SceneApplyRequest, lumalink::SceneApplyRequestSpec>(
        emptyParameterIdDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptyParameterId.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptyParameterId.error().code));

    lumalink::SceneApplyRequest invalidApplyRequest;
    invalidApplyRequest.sceneId = "kinetic-wave";
    invalidApplyRequest.segmentKeys = {};
    const auto invalidApplyEncoded = serializeExpectingResult<lumalink::SceneApplyRequestSpec>(invalidApplyRequest);
    TEST_ASSERT_FALSE(invalidApplyEncoded.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::value_out_of_range),
                      static_cast<int>(invalidApplyEncoded.error().code));

    JsonDocument emptyHomepageSceneIdDocument;
    deserializeJson(emptyHomepageSceneIdDocument, R"({"sceneIds":["kinetic-wave",""]})");
    const auto emptyHomepageSceneId =
        deserializeExpectingResult<lumalink::module::http::HomepageSceneCurationRequest,
                                   lumalink::module::http::HomepageSceneCurationRequestSpec>(
            emptyHomepageSceneIdDocument.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(emptyHomepageSceneId.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(emptyHomepageSceneId.error().code));
}

void test_scene_http_request_specs_generate_constraint_schema_fragments()
{
    JsonDocument applySchema = generateSchemaOrFail<lumalink::SceneApplyRequestSpec>();
    TEST_ASSERT_EQUAL_INT(1, applySchema["properties"]["sceneId"]["minLength"] | 0);
    TEST_ASSERT_EQUAL_INT(1, applySchema["properties"]["segmentKeys"]["minItems"] | 0);
    TEST_ASSERT_EQUAL_INT(1, applySchema["properties"]["segmentKeys"]["items"]["minLength"] | 0);
    TEST_ASSERT_EQUAL_INT(1, applySchema["properties"]["abstractParameters"]["items"]["properties"]["id"]["minLength"] | 0);

    JsonDocument homepageRequestSchema =
        generateSchemaOrFail<lumalink::module::http::HomepageSceneCurationRequestSpec>();
    TEST_ASSERT_EQUAL_INT(1, homepageRequestSchema["properties"]["sceneIds"]["items"]["minLength"] | 0);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_definition_document_spec_round_trips_full_owner_record);
    RUN_TEST(test_id_spec_rejects_invalid_identifier_shapes_and_projects_schema);
    RUN_TEST(test_scene_http_specs_round_trip_library_apply_and_lookup_shapes);
    RUN_TEST(test_scene_http_request_specs_reject_invalid_payloads_on_decode_and_encode);
    RUN_TEST(test_scene_http_request_specs_generate_constraint_schema_fragments);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase4_scene_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}