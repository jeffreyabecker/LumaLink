#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <LumaLinkJson.h>

#include "EffectRegistration.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "modules/presets/firmware/PresetValueStore.h"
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

template <typename Spec> JsonDocument generateSchemaOrFail()
{
    JsonDocument document;
    const auto result = lumalink::json::generate_schema<Spec>(document);
    TEST_ASSERT_TRUE(result.has_value());
    return document;
}

bool schemaIncludesType(const JsonVariantConst schema, const std::string_view expectedType)
{
    const std::string_view directType = schema["type"] | "";
    if (directType == expectedType)
    {
        return true;
    }

    const JsonArrayConst anyOf = schema["anyOf"].as<JsonArrayConst>();
    for (const JsonVariantConst candidate : anyOf)
    {
        if ((candidate["type"] | "") == expectedType)
        {
            return true;
        }
    }

    const JsonArrayConst oneOf = schema["oneOf"].as<JsonArrayConst>();
    for (const JsonVariantConst candidate : oneOf)
    {
        if ((candidate["type"] | "") == expectedType)
        {
            return true;
        }
    }

    return false;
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

void test_effect_parameter_option_and_descriptor_specs_round_trip_owner_models()
{
    const auto option =
        deserializeOrFail<lumalink::render::EffectParameterOption, lumalink::render::EffectParameterOptionSpec>(
            R"({"id":"soft","displayName":"Soft"})");
    TEST_ASSERT_EQUAL_STRING("soft", option.id.c_str());
    TEST_ASSERT_EQUAL_STRING("Soft", option.displayName.c_str());

    const auto descriptor = deserializeOrFail<lumalink::render::EffectParameterDescriptor,
                                              lumalink::render::EffectParameterDescriptorSpec>(
        R"({"id":"speed","displayName":"Speed","icon":"gauge","valueType":"float","controlType":"slider","initialValue":0.5,"minValue":0,"maxValue":1.0,"options":[],"unit":"x"})");

    TEST_ASSERT_EQUAL_STRING("speed", descriptor.id.c_str());
    TEST_ASSERT_TRUE(descriptor.valueType == lumalink::render::EffectParameterValueType::Float);
    TEST_ASSERT_TRUE(descriptor.controlType == lumalink::render::EffectParameterControlType::Slider);
    TEST_ASSERT_TRUE(std::holds_alternative<float>(descriptor.initialValue));
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.5F, std::get<float>(descriptor.initialValue));
    TEST_ASSERT_TRUE(descriptor.unit.has_value());
    TEST_ASSERT_EQUAL_STRING("x", descriptor.unit->c_str());

    lumalink::render::EffectParameterDescriptor encodedDescriptor;
    encodedDescriptor.id = "palette_mode";
    encodedDescriptor.displayName = "Palette Mode";
    encodedDescriptor.icon = "palette";
    encodedDescriptor.valueType = lumalink::render::EffectParameterValueType::Enum;
    encodedDescriptor.controlType = lumalink::render::EffectParameterControlType::Select;
    encodedDescriptor.initialValue = lumalink::render::EffectParameterValue{std::string("soft")};
    encodedDescriptor.minValue = lumalink::render::EffectParameterNumericValue{int32_t{0}};
    encodedDescriptor.maxValue = lumalink::render::EffectParameterNumericValue{int32_t{0}};
    encodedDescriptor.options = {{"soft", "Soft"}, {"hard", "Hard"}};
    encodedDescriptor.unit = std::nullopt;

    JsonDocument encoded = serializeOrFail<lumalink::render::EffectParameterDescriptorSpec>(encodedDescriptor);

    TEST_ASSERT_EQUAL_STRING("palette_mode", encoded["id"] | "");
    TEST_ASSERT_EQUAL_STRING("enum", encoded["valueType"] | "");
    TEST_ASSERT_EQUAL_STRING("select", encoded["controlType"] | "");
    TEST_ASSERT_EQUAL_STRING("soft", encoded["initialValue"] | "");
    TEST_ASSERT_EQUAL_STRING("hard", encoded["options"][1]["id"] | "");
}

void test_palette_document_specs_round_trip_and_preserve_msgpack_shapes()
{
    const auto record = deserializeOrFail<lumalink::PaletteCatalogEntry, lumalink::PaletteCatalogEntrySpec>(
        R"({"kind":"stopped","id":"sunrise","displayName":"Sunrise","stops":"0,000000|255,FFFFFF","parameters":[]})");
    TEST_ASSERT_TRUE(record.kind == lumalink::PaletteKind::Stopped);
    TEST_ASSERT_EQUAL_STRING("sunrise", record.id.c_str());
    TEST_ASSERT_EQUAL_STRING("Sunrise", record.displayName.c_str());
    TEST_ASSERT_TRUE(record.stops.has_value());

    lumalink::PaletteCatalogEntry stoppedPalette{
        .kind = lumalink::PaletteKind::Stopped,
        .id = "custom-sunrise",
        .displayName = "Custom Sunrise",
        .stops = std::string("0,112233|255,AABBCC"),
        .parameters = {},
    };

    JsonDocument stoppedPaletteJson = serializeOrFail<lumalink::PaletteCatalogEntrySpec>(stoppedPalette);
    JsonDocument stoppedPaletteRoundTrip = roundTripMsgPack(stoppedPaletteJson);
    const auto decodedStoppedPalette =
        deserializeOrFail<lumalink::PaletteCatalogEntry, lumalink::PaletteCatalogEntrySpec>(
            stoppedPaletteRoundTrip.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedStoppedPalette == stoppedPalette);

    lumalink::HomepagePaletteCurationDocument homepagePaletteCuration{
        .schemaVersion = 1,
        .kind = "palette-homepage-curation",
        .paletteIds = {"lw.rainbow", "custom-sunrise"},
    };

    JsonDocument homepageJson = serializeOrFail<lumalink::HomepagePaletteCurationDocumentSpec>(homepagePaletteCuration);
    JsonDocument homepageRoundTrip = roundTripMsgPack(homepageJson);
    const auto decodedHomepage =
        deserializeOrFail<lumalink::HomepagePaletteCurationDocument, lumalink::HomepagePaletteCurationDocumentSpec>(
            homepageRoundTrip.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepagePaletteCuration);
}

void test_palette_specs_reject_invalid_ids_and_stop_shapes()
{
    const auto underscoreId = lumalink::json::deserialize<lumalink::PaletteCatalogEntry, lumalink::PaletteCatalogEntrySpec>(
        R"({"kind":"stopped","id":"homepage_palette","displayName":"Homepage","stops":"0,000000|255,FFFFFF","parameters":[]})");
    TEST_ASSERT_TRUE(underscoreId.has_value());
    TEST_ASSERT_EQUAL_STRING("homepage_palette", underscoreId->id.c_str());

    const auto invalidStops =
        lumalink::json::deserialize<lumalink::PaletteCatalogEntry, lumalink::StoppedPaletteCatalogEntrySpec>(
            R"({"kind":"stopped","id":"custom-dawn","displayName":"Custom Dawn","stops":"not-stops","parameters":[]})");
    TEST_ASSERT_FALSE(invalidStops.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::pattern_mismatch),
                      static_cast<int>(invalidStops.error().code));

    lumalink::PaletteCatalogEntry invalidStoppedPalette{
        .kind = lumalink::PaletteKind::Generator,
        .id = "custom-dawn",
        .displayName = "Custom Dawn",
        .stops = std::string("0,000000|255,FFFFFF"),
        .parameters = {},
    };
    JsonDocument invalidStoppedPaletteDocument;
    const auto invalidStoppedEncoded =
        lumalink::json::serialize<lumalink::StoppedPaletteCatalogEntrySpec>(invalidStoppedPalette,
                                                                            invalidStoppedPaletteDocument);
    TEST_ASSERT_FALSE(invalidStoppedEncoded.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(invalidStoppedEncoded.error().code));

    const auto homepageIds = lumalink::json::deserialize<lumalink::HomepagePaletteCurationDocument,
                                                         lumalink::HomepagePaletteCurationDocumentSpec>(
        R"({"schemaVersion":1,"kind":"palette-homepage-curation","paletteIds":["lw.rainbow",""]})");
    TEST_ASSERT_FALSE(homepageIds.has_value());
    TEST_ASSERT_EQUAL(static_cast<int>(lumalink::json::error_code::validation_failed),
                      static_cast<int>(homepageIds.error().code));
}

void test_preset_key_spec_rejects_invalid_path_shapes_and_projects_schema()
{
    const auto invalidSegment = lumalink::json::deserialize<std::string, lumalink::PresetKeySpec>("rooms//movie-night");
    TEST_ASSERT_FALSE(invalidSegment.has_value());

    std::string tooLong(lumalink::PresetValueStore::MaxKeyLength + 1, 'a');
    const auto tooLongKey = lumalink::json::deserialize<std::string, lumalink::PresetKeySpec>(tooLong);
    TEST_ASSERT_FALSE(tooLongKey.has_value());

    JsonDocument presetKeySchema = generateSchemaOrFail<lumalink::PresetKeySpec>();
    TEST_ASSERT_EQUAL_INT(1, presetKeySchema["minLength"] | 0);
    TEST_ASSERT_EQUAL_STRING("^[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*$", presetKeySchema["pattern"] | "");
}

void test_scene_phase3_specs_round_trip_owner_and_document_models()
{
    const auto choice = deserializeOrFail<lumalink::SceneLookupChoice, lumalink::SceneLookupChoiceSpec>(
        R"({"displayName":"Bias","value":1.5})");
    TEST_ASSERT_EQUAL_STRING("Bias", choice.displayName.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<double>(choice.value));

    const auto builtIn = deserializeOrFail<lumalink::SceneBuiltInLookupDefinition,
                                           lumalink::SceneBuiltInLookupDefinitionSpec>(
        R"({"builtInType":"waveform","choices":[{"displayName":"Sine","value":"sine"},{"displayName":"Triangle","value":"triangle"}]})");
    TEST_ASSERT_EQUAL_STRING("waveform", builtIn.builtInType.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, builtIn.choices.size());

    const auto descriptor = deserializeOrFail<lumalink::SceneAbstractParameterDescriptor,
                                              lumalink::SceneAbstractParameterDescriptorSpec>(
        R"({"id":"waveform","displayName":"Waveform","type":"Lookup","minValue":null,"maxValue":null,"defaultValue":null,"choices":[],"defaultChoice":4,"builtInType":"waveform","unit":null,"icon":"wave"})");
    TEST_ASSERT_EQUAL_STRING("waveform", descriptor.id.c_str());
    TEST_ASSERT_TRUE(descriptor.type == lumalink::SceneAbstractParameterType::Lookup);
    TEST_ASSERT_TRUE(descriptor.defaultChoice.has_value());
    TEST_ASSERT_EQUAL_UINT32(4, *descriptor.defaultChoice);
    TEST_ASSERT_TRUE(descriptor.builtInType.has_value());

    const auto expression =
        deserializeOrFail<lumalink::SceneExpressionValue, lumalink::SceneExpressionValueSpec>(R"({"expr":"tick * 2"})");
    TEST_ASSERT_EQUAL_STRING("tick * 2", expression.expression.c_str());

    const auto reference =
        deserializeOrFail<lumalink::SceneReferenceValue, lumalink::SceneReferenceValueSpec>(R"({"ref":"waveform"})");
    TEST_ASSERT_EQUAL_STRING("waveform", reference.parameterId.c_str());

    const auto stageValueString =
        deserializeOrFail<lumalink::SceneStageParameterValue, lumalink::SceneStageParameterValueSpec>(R"("soft")");
    TEST_ASSERT_TRUE(std::holds_alternative<lumalink::SceneScalarValue>(stageValueString));

    const auto stageValueExpression =
        deserializeOrFail<lumalink::SceneStageParameterValue, lumalink::SceneStageParameterValueSpec>(
            R"({"expr":"tick"})");
    TEST_ASSERT_TRUE(std::holds_alternative<lumalink::SceneExpressionValue>(stageValueExpression));

    lumalink::HomepageSceneCurationDocument homepageSceneCuration{
        .kind = "scene-homepage-curation",
        .sceneIds = {"kinetic-sunrise", "ambient-wave"},
    };

    JsonDocument homepageJson = serializeOrFail<lumalink::HomepageSceneCurationDocumentSpec>(homepageSceneCuration);
    const auto decodedHomepage =
        deserializeOrFail<lumalink::HomepageSceneCurationDocument, lumalink::HomepageSceneCurationDocumentSpec>(
            homepageJson.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(decodedHomepage == homepageSceneCuration);
}

void test_phase3_specs_generate_expected_schema_fragments()
{
    JsonDocument effectSchema = generateSchemaOrFail<lumalink::render::EffectParameterDescriptorSpec>();
    TEST_ASSERT_EQUAL_STRING("object", effectSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("string", effectSchema["properties"]["id"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("array", effectSchema["properties"]["options"]["type"] | "");

    JsonDocument stoppedPaletteSchema = generateSchemaOrFail<lumalink::PaletteCatalogEntrySpec>();
    TEST_ASSERT_EQUAL_STRING("string", stoppedPaletteSchema["properties"]["kind"]["type"] | "");
    TEST_ASSERT_EQUAL_INT(1, stoppedPaletteSchema["properties"]["id"]["minLength"] | 0);
    TEST_ASSERT_EQUAL_STRING("^[a-z0-9]+(?:[-._][a-z0-9]+)*$",
                             stoppedPaletteSchema["properties"]["id"]["pattern"] | "");
    TEST_ASSERT_EQUAL_INT(1, stoppedPaletteSchema["properties"]["displayName"]["minLength"] | 0);
    TEST_ASSERT_TRUE(schemaIncludesType(stoppedPaletteSchema["properties"]["stops"].as<JsonVariantConst>(), "string"));

    JsonDocument sceneDescriptorSchema = generateSchemaOrFail<lumalink::SceneAbstractParameterDescriptorSpec>();
    TEST_ASSERT_EQUAL_STRING("object", sceneDescriptorSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("array", sceneDescriptorSchema["properties"]["choices"]["type"] | "");

    JsonDocument presetKeysSchema = generateSchemaOrFail<lumalink::PresetKeysSpec>();
    TEST_ASSERT_EQUAL_STRING("array", presetKeysSchema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("^[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*$", presetKeysSchema["items"]["pattern"] | "");

    JsonDocument sceneHomepageSchema = generateSchemaOrFail<lumalink::HomepageSceneCurationDocumentSpec>();
    TEST_ASSERT_EQUAL_STRING("array", sceneHomepageSchema["properties"]["sceneIds"]["type"] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_effect_parameter_option_and_descriptor_specs_round_trip_owner_models);
    RUN_TEST(test_palette_document_specs_round_trip_and_preserve_msgpack_shapes);
    RUN_TEST(test_palette_specs_reject_invalid_ids_and_stop_shapes);
    RUN_TEST(test_preset_key_spec_rejects_invalid_path_shapes_and_projects_schema);
    RUN_TEST(test_scene_phase3_specs_round_trip_owner_and_document_models);
    RUN_TEST(test_phase3_specs_generate_expected_schema_fragments);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase3_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}