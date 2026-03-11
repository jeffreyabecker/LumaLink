#include <array>
#include <fstream>
#include <vector>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "config/PaletteConfig.h"
#include "render/DefaultEffect.h"
#include "render/RenderPipeline.h"
#include "output/OutputFactory.h"
#include "output/OutputManager.h"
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
using PicoLED::RenderPipeline;
using PicoLED::ResolvedPalette;
using PicoLED::Render::DefaultEffect;
using PicoLED::Test::HostFsFixture;

namespace
{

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

struct PipelineFixture
{
    explicit PipelineFixture(const char* selectedPaletteId, const uint32_t length, const uint32_t frameIntervalMs = 16)
        : configurationManager(hostFs.rootPath().empty() ? HostFsFixture{}.filesystem() : hostFs.filesystem(),
                               "/config"),
          paletteManager(configurationManager), outputManager(configurationManager),
          pipeline(outputManager, paletteManager), selectedPaletteId(selectedPaletteId),
          frameIntervalMs(frameIntervalMs)
    {
        (void)length;
    }

    HostFsFixture hostFs;
    ConfigurationManager configurationManager;
    PaletteManager paletteManager;
    OutputManager outputManager;
    RenderPipeline pipeline;
    std::string selectedPaletteId;
    uint32_t frameIntervalMs = 16;
};

void initializePipelineFixture(PipelineFixture& fixture, const uint32_t length)
{
    TEST_ASSERT_TRUE(fixture.configurationManager.begin());
    TEST_ASSERT_TRUE(fixture.paletteManager.begin());
    TEST_ASSERT_TRUE(fixture.outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(length);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", length), std::move(bus)));
    TEST_ASSERT_TRUE(fixture.outputManager.adoptOutputsBuildResult(std::move(buildResult)));
    TEST_ASSERT_TRUE(fixture.pipeline.registerSegment("main", fixture.selectedPaletteId,
                                                      std::make_unique<DefaultEffect>(fixture.frameIntervalMs)));
    TEST_ASSERT_TRUE(fixture.pipeline.begin());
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
    PipelineFixture fixture("aurora", 3);
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 3);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));

    PicoLED::RuntimePaletteHandle aurora = fixture.paletteManager.resolvePalette("aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    std::vector<OutputSurfaceColor> expected(3);
    TEST_ASSERT_EQUAL_UINT32(3, PicoLED::samplePalette(*aurora, 0, expected));

    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
{
    PipelineFixture fixture("missing-palette", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));

    PicoLED::RuntimePaletteHandle fallback = fixture.paletteManager.resolvePalette("missing-palette");
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<OutputSurfaceColor> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, PicoLED::samplePalette(*fallback, 0, expected));

    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_uses_generator_backed_resolved_palette_after_refresh()
{
    PipelineFixture fixture("rainbow", 4);
    writeGeneratorCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 4);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    const std::vector<OutputSurfaceColor> before = renderedPixels(fixture.outputManager);

    TEST_ASSERT_TRUE(fixture.paletteManager.refreshGeneratedPalettes());
    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<OutputSurfaceColor> after = renderedPixels(fixture.outputManager);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_selected_palette_after_palette_edit()
{
    PipelineFixture fixture("aurora", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    const std::vector<OutputSurfaceColor> before = renderedPixels(fixture.outputManager);

    const PaletteDefinitionConfig updatedAurora =
        makeStopPalette("aurora", "Aurora Updated", 10.0, "0,FF0000|255,00FF00");
    TEST_ASSERT_TRUE(fixture.paletteManager.upsertPalette(updatedAurora));
    TEST_ASSERT_TRUE(fixture.pipeline.setSegmentPalette("main", "aurora"));

    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<OutputSurfaceColor> after = renderedPixels(fixture.outputManager);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_removed_palette_to_fallback()
{
    PipelineFixture fixture("aurora", 2);
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    TEST_ASSERT_TRUE(fixture.paletteManager.removePalette("aurora"));
    TEST_ASSERT_TRUE(fixture.pipeline.setSegmentPalette("main", "aurora"));

    PicoLED::RuntimePaletteHandle fallback = fixture.paletteManager.resolvePalette("aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<OutputSurfaceColor> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, PicoLED::samplePalette(*fallback, 0, expected));

    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<OutputSurfaceColor> actual = renderedPixels(fixture.outputManager);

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