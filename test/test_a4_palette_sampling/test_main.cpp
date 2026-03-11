#include <array>
#include <fstream>
#include <vector>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "config/PaletteConfig.h"
#include "output/OutputFactory.h"
#include "output/OutputManager.h"
#include "render/PaletteFillRenderer.h"
#include "HostFsFixture.h"

using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::OutputBuildResult;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::OutputManager;
using PicoLED::OutputSurfaceColor;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteManager;
using PicoLED::PaletteRuntimeColor;
using PicoLED::PaletteSourceKind;
using PicoLED::ResolvedPalette;
using PicoLED::Render::PaletteFillRenderer;
using PicoLED::Test::HostFsFixture;

namespace lwcp = lw::colors::palettes;

namespace
{

using RuntimePalette = lwcp::Palette<PaletteRuntimeColor>;

void writeFile(const std::filesystem::path& path, const char* content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path.string(), std::ios::binary | std::ios::trunc);
    file << content;
}

void writeDefaultCatalog(HostFsFixture& fixture)
{
    writeFile(fixture.rootPath() / "config" / "default-palettes.json", R"({
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "fallback",
      "displayName": "Fallback",
      "sortOrder": 20.0,
      "source": {
        "stops": "0,000000|255,FFFFFF"
      }
    },
    {
      "id": "aurora",
      "displayName": "Aurora",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,000033|255,00FFCC"
      }
    }
  ]
})");
}

void writeGeneratorCatalog(HostFsFixture& fixture)
{
    writeFile(fixture.rootPath() / "config" / "default-palettes.json", R"({
  "$schema": "./default-palettes.schema.json",
  "version": 1,
  "palettes": [
    {
      "id": "static-base",
      "displayName": "Static Base",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,000000|255,FFFFFF"
      }
    },
    {
      "id": "rainbow",
      "displayName": "Rainbow",
      "sortOrder": 20.0,
      "source": {
        "generatorId": "lw.rainbow",
        "params": {
          "stopCount": 4,
          "saturation": 1.0,
          "brightness": 1.0,
          "hueOffset": 0,
          "updateStep": 1
        }
      }
    }
  ]
})");
}

PaletteDefinitionConfig makeStopPalette(const char* id, const char* displayName, double sortOrder, const char* stops)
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

class FakePixelBus : public lw::IPixelBus<OutputSurfaceColor>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override {}

    [[nodiscard]] bool isReadyToUpdate() const override { return true; }

    lw::PixelView<OutputSurfaceColor>& pixels() override { return view_; }

    const lw::PixelView<OutputSurfaceColor>& pixels() const override { return view_; }

  private:
    [[nodiscard]] lw::PixelView<OutputSurfaceColor>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<OutputSurfaceColor>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<OutputSurfaceColor> pixels_;
    std::vector<lw::PixelView<OutputSurfaceColor>::ChunkType> chunks_;
    lw::PixelView<OutputSurfaceColor> view_;
};

OutputDescriptor makeDescriptor(const char* key, const uint32_t length)
{
    OutputDescriptor descriptor;
    descriptor.kind = OutputKind::Strip;
    descriptor.key = key;
    descriptor.length = length;
    descriptor.enabled = true;
    return descriptor;
}

RuntimePalette makeRuntimePalette(const ResolvedPalette& palette)
{
    RuntimePalette::StorageType stops;
    stops.reserve(palette.stops.size());

    for (const PicoLED::GradientStop& stop : palette.stops)
    {
        stops.push_back(lwcp::PaletteStop<PaletteRuntimeColor>{stop.position, stop.color});
    }

    return RuntimePalette(std::move(stops));
}

lwcp::PaletteSampleOptions<PaletteRuntimeColor> defaultSampleOptions()
{
    return {};
}

std::size_t sampleResolvedPalette(const ResolvedPalette& palette, const std::vector<std::size_t>& indexes,
                                  std::span<PaletteRuntimeColor> output)
{
    const RuntimePalette runtimePalette = makeRuntimePalette(palette);
    return lwcp::samplePalette(runtimePalette, indexes, output, defaultSampleOptions());
}

std::vector<std::size_t> makePaletteIndexes(const uint32_t length)
{
    std::vector<std::size_t> indexes(length);
    if (length == 0)
    {
        return indexes;
    }

    if (length == 1)
    {
        indexes[0] = 0;
        return indexes;
    }

    for (uint32_t index = 0; index < length; ++index)
    {
        indexes[index] = static_cast<std::size_t>((index * 255u) / (length - 1u));
    }

    return indexes;
}

struct RendererFixture
{
    explicit RendererFixture(const char* selectedPaletteId, const uint32_t length)
        : configurationManager(hostFs.rootPath().empty() ? HostFsFixture{}.filesystem() : hostFs.filesystem(),
                               "/config"),
          paletteManager(configurationManager), outputManager(configurationManager),
          renderer(outputManager.bindSegment("main"), paletteManager, selectedPaletteId, 16)
    {
    }

    HostFsFixture hostFs;
    ConfigurationManager configurationManager;
    PaletteManager paletteManager;
    OutputManager outputManager;
    PaletteFillRenderer renderer;
};

void initializeRendererFixture(RendererFixture& fixture, const uint32_t length)
{
    TEST_ASSERT_TRUE(fixture.configurationManager.begin());
    TEST_ASSERT_TRUE(fixture.paletteManager.begin());
    TEST_ASSERT_TRUE(fixture.outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(length);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", length), std::move(bus)));
    TEST_ASSERT_TRUE(fixture.outputManager.adoptBuildResult(std::move(buildResult)));
}

std::vector<OutputSurfaceColor> renderedPixels(const OutputManager& outputManager)
{
    const PicoLED::BuiltOutput* output = outputManager.outputs().findByKey("main");
    TEST_ASSERT_NOT_NULL(output);
    const lw::PixelView<OutputSurfaceColor>* pixels = output->pixelsOrNull();
    TEST_ASSERT_NOT_NULL(pixels);

    std::vector<OutputSurfaceColor> result(pixels->size());
    for (std::size_t index = 0; index < pixels->size(); ++index)
    {
        result[index] = (*pixels)[index];
    }

    return result;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_palette_sampling_samples_static_palette_by_id()
{
    RendererFixture fixture("aurora", 3);
    writeDefaultCatalog(fixture.hostFs);
    initializeRendererFixture(fixture, 3);

    fixture.renderer.renderFrame(0);

    const ResolvedPalette& aurora = fixture.paletteManager.resolveResolvedPalette("aurora");
    const std::vector<std::size_t> indexes = makePaletteIndexes(3);
    std::vector<OutputSurfaceColor> expected(3);
    TEST_ASSERT_EQUAL_UINT32(3, sampleResolvedPalette(aurora, indexes, expected));

    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);
    TEST_ASSERT_TRUE(actual == expected);
    TEST_ASSERT_EQUAL_STRING("aurora", std::string(fixture.renderer.resolvedPaletteId()).c_str());
    TEST_ASSERT_FALSE(fixture.renderer.usingFallback());
}

void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
{
    RendererFixture fixture("missing-palette", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializeRendererFixture(fixture, 2);

    fixture.renderer.renderFrame(0);

    const ResolvedPalette& fallback = fixture.paletteManager.resolveResolvedPalette("missing-palette");
    const std::vector<std::size_t> indexes = makePaletteIndexes(2);
    std::vector<OutputSurfaceColor> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, sampleResolvedPalette(fallback, indexes, expected));

    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);
    TEST_ASSERT_TRUE(actual == expected);
    TEST_ASSERT_EQUAL_STRING("fallback", std::string(fixture.renderer.resolvedPaletteId()).c_str());
    TEST_ASSERT_TRUE(fixture.renderer.usingFallback());
}

void test_palette_sampling_uses_generator_backed_resolved_palette_after_refresh()
{
    RendererFixture fixture("rainbow", 4);
    writeGeneratorCatalog(fixture.hostFs);
    initializeRendererFixture(fixture, 4);

    fixture.renderer.renderFrame(0);
    const std::vector<OutputSurfaceColor> before = renderedPixels(fixture.outputManager);

    TEST_ASSERT_TRUE(fixture.paletteManager.refreshGeneratedPalettes());
    fixture.renderer.renderFrame(1);
    const std::vector<OutputSurfaceColor> after = renderedPixels(fixture.outputManager);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_selected_palette_after_palette_edit()
{
    RendererFixture fixture("aurora", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializeRendererFixture(fixture, 2);

    fixture.renderer.renderFrame(0);
    const std::vector<OutputSurfaceColor> before = renderedPixels(fixture.outputManager);

    const PaletteDefinitionConfig updatedAurora =
        makeStopPalette("aurora", "Aurora Updated", 10.0, "0,FF0000|255,00FF00");
    TEST_ASSERT_TRUE(fixture.paletteManager.upsertPalette(updatedAurora));

    fixture.renderer.renderFrame(1);
    const std::vector<OutputSurfaceColor> after = renderedPixels(fixture.outputManager);

    TEST_ASSERT_EQUAL_STRING("aurora", std::string(fixture.renderer.resolvedPaletteId()).c_str());
    TEST_ASSERT_FALSE(fixture.renderer.usingFallback());
    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_removed_palette_to_fallback()
{
    RendererFixture fixture("aurora", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializeRendererFixture(fixture, 2);

    fixture.renderer.renderFrame(0);
    TEST_ASSERT_TRUE(fixture.paletteManager.removePalette("aurora"));

    const ResolvedPalette& fallback = fixture.paletteManager.resolveResolvedPalette("aurora");
    const std::vector<std::size_t> indexes = makePaletteIndexes(2);
    std::vector<OutputSurfaceColor> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, sampleResolvedPalette(fallback, indexes, expected));

    fixture.renderer.renderFrame(1);
    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);

    TEST_ASSERT_EQUAL_STRING("fallback", std::string(fixture.renderer.resolvedPaletteId()).c_str());
    TEST_ASSERT_TRUE(fixture.renderer.usingFallback());
    TEST_ASSERT_TRUE(actual == expected);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_sampling_samples_static_palette_by_id);
    RUN_TEST(test_palette_sampling_missing_palette_id_uses_resolved_fallback);
    RUN_TEST(test_palette_sampling_uses_generator_backed_resolved_palette_after_refresh);
    RUN_TEST(test_palette_binding_rebinds_selected_palette_after_palette_edit);
    RUN_TEST(test_palette_binding_rebinds_removed_palette_to_fallback);
    return UNITY_END();
}