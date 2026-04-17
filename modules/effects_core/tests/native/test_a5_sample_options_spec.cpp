#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/effects/SampleOptionsSpec.h"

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

bool schemaIncludesEnumValue(const JsonVariantConst schema, const std::string_view expectedValue)
{
    const JsonArrayConst enumValues = schema["enum"].as<JsonArrayConst>();
    for (const JsonVariantConst candidate : enumValues)
    {
        if ((candidate | "") == expectedValue)
        {
            return true;
        }
    }

    const JsonArrayConst anyOf = schema["anyOf"].as<JsonArrayConst>();
    for (const JsonVariantConst candidate : anyOf)
    {
        if ((candidate["const"] | "") == expectedValue)
        {
            return true;
        }
    }

    const JsonArrayConst oneOf = schema["oneOf"].as<JsonArrayConst>();
    for (const JsonVariantConst candidate : oneOf)
    {
        if ((candidate["const"] | "") == expectedValue)
        {
            return true;
        }
    }

    return false;
}

} // namespace

void test_sample_options_spec_round_trips_palette_sample_options_for_lw_color()
{
    using Options = lw::colors::palettes::PaletteSampleOptions<lw::Color>;

    const Options decoded = deserializeOrFail<Options, lumalink::effects::SampleOptionsSpec>(
        R"({"brightnessScale":12345,"outOfRangeColor":"010203","wrapMode":"mirror","blendMode":"dithered_linear","tieBreakPolicy":"right","quantizedLevels":7,"scaledSampleCount":42})");

    TEST_ASSERT_EQUAL_UINT16(12345U, decoded.brightnessScale);
    TEST_ASSERT_EQUAL_UINT16(257U, decoded.outOfRangeColor['R']);
    TEST_ASSERT_EQUAL_UINT16(514U, decoded.outOfRangeColor['G']);
    TEST_ASSERT_EQUAL_UINT16(771U, decoded.outOfRangeColor['B']);
    TEST_ASSERT_EQUAL_UINT16(0U, decoded.outOfRangeColor['C']);
    TEST_ASSERT_EQUAL_UINT16(0U, decoded.outOfRangeColor['W']);
    TEST_ASSERT_TRUE(decoded.wrapMode == lw::colors::palettes::WrapMode::Mirror);
    TEST_ASSERT_TRUE(decoded.blendMode == lw::colors::palettes::BlendMode::DitheredLinear);
    TEST_ASSERT_TRUE(decoded.tieBreakPolicy == lw::colors::palettes::TieBreakPolicy::Right);
    TEST_ASSERT_EQUAL_UINT8(7U, decoded.quantizedLevels);
    TEST_ASSERT_EQUAL_UINT32(42U, decoded.scaledSampleCount);

    const Options options{
        .brightnessScale = 23456U,
        .outOfRangeColor = lw::Color{2570, 5140, 7710, 40, 50},
        .wrapMode = lw::colors::palettes::WrapMode::HoldLast,
        .blendMode = lw::colors::palettes::BlendMode::Smoothstep,
        .tieBreakPolicy = lw::colors::palettes::TieBreakPolicy::Left,
        .quantizedLevels = 9U,
        .scaledSampleCount = 12U,
    };

    JsonDocument encoded = serializeOrFail<lumalink::effects::SampleOptionsSpec>(options);
    TEST_ASSERT_EQUAL_INT(23456, encoded["brightnessScale"] | -1);
    TEST_ASSERT_EQUAL_STRING("hold_last", encoded["wrapMode"] | "");
    TEST_ASSERT_EQUAL_STRING("smoothstep", encoded["blendMode"] | "");
    TEST_ASSERT_EQUAL_STRING("left", encoded["tieBreakPolicy"] | "");
    TEST_ASSERT_EQUAL_INT(9, encoded["quantizedLevels"] | -1);
    TEST_ASSERT_EQUAL_INT(12, encoded["scaledSampleCount"] | -1);
    TEST_ASSERT_EQUAL_STRING("0A141E", encoded["outOfRangeColor"] | "");
}

void test_sample_options_spec_generates_object_schema_with_enum_fields()
{
    JsonDocument schema = generateSchemaOrFail<lumalink::effects::SampleOptionsSpec>();

    TEST_ASSERT_EQUAL_STRING("object", schema["type"] | "");
    TEST_ASSERT_EQUAL_STRING("string", schema["properties"]["outOfRangeColor"]["type"] | "");
    TEST_ASSERT_TRUE(schemaIncludesEnumValue(schema["properties"]["wrapMode"].as<JsonVariantConst>(), "circular"));
    TEST_ASSERT_TRUE(schemaIncludesEnumValue(schema["properties"]["tieBreakPolicy"].as<JsonVariantConst>(), "left"));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_sample_options_spec_round_trips_palette_sample_options_for_lw_color);
    RUN_TEST(test_sample_options_spec_generates_object_schema_with_enum_fields);
    return UNITY_END();
}

int run_test_a5_sample_options_spec()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}