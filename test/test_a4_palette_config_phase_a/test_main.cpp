#include <limits>
#include <vector>

#include <unity.h>

#include "config/PaletteConfig.h"
#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::PaletteCatalogConfig;
using PicoLED::PaletteConfigIssue;
using PicoLED::PaletteConfigIssueCode;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteSourceKind;
using PicoLED::Test::HostFsFixture;

namespace
{

std::map<std::string, std::string> parseParams(const char* paramsJson)
{
    JsonDocument document;
    const DeserializationError error = deserializeJson(document, paramsJson);
    if (error || !document.is<JsonObjectConst>())
    {
        return {};
    }

    return PicoLED::Detail::readPaletteParamsMap(document.as<JsonObjectConst>());
}

std::size_t countIssues(const std::vector<PaletteConfigIssue>& issues, const PaletteConfigIssueCode code)
{
    std::size_t count = 0;
    for (const PaletteConfigIssue& issue : issues)
    {
        if (issue.code == code)
        {
            ++count;
        }
    }

    return count;
}

PaletteDefinitionConfig makeStopPalette(const char* id, const char* displayName, const double sortOrder,
                                        const char* stops)
{
    PaletteDefinitionConfig palette;
    palette.id = id;
    palette.displayName = displayName;
    palette.sortOrder = sortOrder;
    palette.source.kind = PaletteSourceKind::Stops;
    palette.source.stops = stops;
    palette.source.hasStopsField = true;
    return palette;
}

PaletteDefinitionConfig makeGeneratorPalette(const char* id, const char* displayName, const double sortOrder,
                                             const char* generatorId, const char* paramsJson)
{
    PaletteDefinitionConfig palette;
    palette.id = id;
    palette.displayName = displayName;
    palette.sortOrder = sortOrder;
    palette.source.kind = PaletteSourceKind::Generator;
    palette.source.generatorId = generatorId;
    palette.source.params = parseParams(paramsJson);
    palette.source.hasGeneratorField = true;
    palette.source.hasParamsField = true;
    palette.source.hasParamsObject = true;
    return palette;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_palette_catalog_roundtrip_supports_stop_and_generator_sources()
{
    PaletteCatalogConfig catalog;
    catalog.palettes.push_back(makeStopPalette("sunset", "Sunset", 10.0, "0,000000|255,FFFFFF"));
    catalog.palettes.push_back(
        makeGeneratorPalette("rainbow-soft", "Rainbow Soft", 20.0, "lw.rainbow", "{\"stopCount\":16}"));

    JsonObject written = catalog.toJsonObject();
    TEST_ASSERT_EQUAL_STRING("./palettes.schema.json", written["$schema"] | "");
    TEST_ASSERT_EQUAL_UINT32(1, written["version"] | 0);

    JsonArrayConst palettesJson = written["palettes"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(2, palettesJson.size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", palettesJson[1]["source"]["generatorId"] | "");
    TEST_ASSERT_EQUAL_UINT32(16, palettesJson[1]["source"]["params"]["stopCount"] | 0);

    const PaletteCatalogConfig readBack = PaletteCatalogConfig::fromJsonObject(written);
    TEST_ASSERT_EQUAL_UINT32(2, readBack.palettes.size());
    TEST_ASSERT_EQUAL_STRING("sunset", readBack.palettes[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow Soft", readBack.palettes[1].displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", readBack.palettes[1].source.generatorId.c_str());
    TEST_ASSERT_TRUE(readBack.validate().empty());
}

void test_palette_catalog_without_palette_array_returns_empty_catalog()
{
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();

    const PaletteCatalogConfig parsed = PaletteCatalogConfig::fromJsonObject(root);
    TEST_ASSERT_EQUAL_UINT32(1, parsed.version);
    TEST_ASSERT_TRUE(parsed.palettes.empty());
    TEST_ASSERT_TRUE(parsed.validate().empty());
}

void test_palette_catalog_validation_reports_structural_issues()
{
    PaletteCatalogConfig catalog;

    PaletteDefinitionConfig invalidStopPalette = makeStopPalette("Bad Id", "", 10.0, "0,GGGGGG");
    invalidStopPalette.sortOrder = std::numeric_limits<double>::infinity();
    catalog.palettes.push_back(invalidStopPalette);

    catalog.palettes.push_back(makeStopPalette("duplicate", "First Duplicate", 20.0, "0,000000|255,FFFFFF"));
    catalog.palettes.push_back(makeStopPalette("duplicate", "Second Duplicate", 30.0, "0,FFFFFF|255,000000"));

    PaletteDefinitionConfig conflicting = makeStopPalette("conflict", "Conflict", 40.0, "0,000000|255,FFFFFF");
    conflicting.source.generatorId = "lw.rainbow";
    conflicting.source.hasGeneratorField = true;
    conflicting.source.hasParamsField = true;
    conflicting.source.hasParamsObject = true;
    conflicting.source.params = parseParams("{\"stopCount\":16}");
    catalog.palettes.push_back(conflicting);

    PaletteDefinitionConfig missingGenerator = makeGeneratorPalette("generator", "Generator", 50.0, "", "{}");
    missingGenerator.source.hasParamsField = false;
    catalog.palettes.push_back(missingGenerator);

    const std::vector<PaletteConfigIssue> issues = catalog.validate();
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::InvalidId));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::MissingDisplayName));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::InvalidSortOrder));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::InvalidStops));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::DuplicateId));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::ConflictingSourceShape));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::MissingGeneratorId));
    TEST_ASSERT_EQUAL_UINT32(1, countIssues(issues, PaletteConfigIssueCode::MissingGeneratorParams));
}

void test_palette_catalog_validation_rejects_unknown_or_invalid_generator_params()
{
    PaletteCatalogConfig catalog;
    catalog.palettes.push_back(
        makeGeneratorPalette("unknown-generator", "Unknown Generator", 10.0, "lw.unknown", "{\"stopCount\":4}"));
    catalog.palettes.push_back(
        makeGeneratorPalette("bad-rainbow", "Bad Rainbow", 20.0, "lw.rainbow", "{\"stopCount\":1,\"brightness\":2.0}"));
    catalog.palettes.push_back(makeGeneratorPalette("bad-temporal", "Bad Temporal", 30.0, "lw.temporal-rainbow",
                                                    "{\"stepIndex\":4294967296}"));
    catalog.palettes.push_back(
        makeGeneratorPalette("legacy-rainbow", "Legacy Rainbow", 40.0, "lw.rainbow", "{\"updateStep\":1}"));
    catalog.palettes.push_back(
        makeGeneratorPalette("legacy-temporal", "Legacy Temporal", 50.0, "lw.temporal-rainbow", "{\"updateStep\":3}"));

    const std::vector<PaletteConfigIssue> issues = catalog.validate();
    TEST_ASSERT_EQUAL_UINT32(5, countIssues(issues, PaletteConfigIssueCode::InvalidGeneratorParams));
}

void test_palette_catalog_validation_accepts_documented_stop_color_widths()
{
    PaletteCatalogConfig catalog;
    catalog.palettes.push_back(makeStopPalette("rgb", "RGB", 10.0, "0,112233|255,AABBCC"));
    catalog.palettes.push_back(makeStopPalette("rgbw", "RGBW", 20.0, "0,11223344|255,AABBCCDD"));
    catalog.palettes.push_back(makeStopPalette("rgbcw", "RGBCW", 30.0, "0,1122334455|255,AABBCCDDEE"));

    const std::vector<PaletteConfigIssue> issues = catalog.validate();
    TEST_ASSERT_TRUE(issues.empty());
}

void test_configuration_manager_roundtrips_palette_catalog()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");
    TEST_ASSERT_TRUE(manager.begin());

    PaletteCatalogConfig written;
    written.palettes.push_back(makeStopPalette("sunset", "Sunset", 10.0, "0,780000|255,0000A0"));
    written.palettes.push_back(makeGeneratorPalette("rainbow-soft", "Rainbow Soft", 20.0, "lw.rainbow",
                                                    "{\"stopCount\":16,\"brightness\":1.0}"));

    TEST_ASSERT_TRUE(manager.write("palettes", written));

    const PaletteCatalogConfig readBack = manager.read<PaletteCatalogConfig>("palettes");
    TEST_ASSERT_EQUAL_UINT32(2, readBack.palettes.size());
    TEST_ASSERT_EQUAL_STRING("sunset", readBack.palettes[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow Soft", readBack.palettes[1].displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", readBack.palettes[1].source.generatorId.c_str());
    TEST_ASSERT_TRUE(readBack.validate().empty());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_catalog_roundtrip_supports_stop_and_generator_sources);
    RUN_TEST(test_palette_catalog_without_palette_array_returns_empty_catalog);
    RUN_TEST(test_palette_catalog_validation_reports_structural_issues);
    RUN_TEST(test_palette_catalog_validation_rejects_unknown_or_invalid_generator_params);
    RUN_TEST(test_palette_catalog_validation_accepts_documented_stop_color_widths);
    RUN_TEST(test_configuration_manager_roundtrips_palette_catalog);
    return UNITY_END();
}