#include <array>
#include <fstream>
#include <vector>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "kernel/RenderingManager.h"
#include "config/PaletteConfig.h"
#include "render/PaletteFactory.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"
#include "render/RenderState.h"
#include "render/OutputFactory.h"
#include "HostFsFixture.h"
#include "RenderPipelineTestAccess.h"

using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::OutputBuildResult;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::PaletteDefinitionConfig;
using PicoLED::PaletteManager;
using PicoLED::PaletteSourceKind;
using PicoLED::RenderingManager;
using PicoLED::RenderPipeline;
using PicoLED::Test::HostFsFixture;

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";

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
      "id": "cycle",
      "displayName": "Cycle",
      "sortOrder": 20.0,
      "source": {
        "generatorId": "lw.random-cycle",
        "params": {
          "stopCount": 4,
          "seed": 1234,
          "cycleStep": 8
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

class FakePixelBus : public lw::IPixelBus<PicoLED::Color>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override {}

    [[nodiscard]] bool isReadyToUpdate() const override { return true; }

    lw::PixelView<PicoLED::Color>& pixels() override { return view_; }

    const lw::PixelView<PicoLED::Color>& pixels() const override { return view_; }

  private:
    [[nodiscard]] lw::PixelView<PicoLED::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<PicoLED::Color>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<PicoLED::Color> pixels_;
    std::vector<lw::PixelView<PicoLED::Color>::ChunkType> chunks_;
    lw::PixelView<PicoLED::Color> view_;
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
    explicit PipelineFixture(const char* selectedPaletteId)
        : configurationManager(hostFs.filesystem(), "/config"), paletteManager(configurationManager),
          renderingManager(configurationManager), pipeline(renderingManager, paletteManager, renderCommandQueue),
          selectedPaletteId(selectedPaletteId)
    {
        renderingManager.bindRenderCommandQueue(renderCommandQueue);
    }

    HostFsFixture hostFs;
    ConfigurationManager configurationManager;
    PaletteManager paletteManager;
    RenderingManager renderingManager;
    InMemoryRenderCommandQueue renderCommandQueue{};
    RenderPipeline pipeline;
    std::string selectedPaletteId;
};

ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteId)
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::move(key);
    segment.paletteId = std::move(paletteId);
    return segment;
}

void initializePipelineFixture(PipelineFixture& fixture, const uint32_t length)
{
    TEST_ASSERT_TRUE(fixture.configurationManager.begin());
    TEST_ASSERT_TRUE(fixture.paletteManager.begin());
    TEST_ASSERT_TRUE(fixture.renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(length);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", length), std::move(bus)));
    TEST_ASSERT_TRUE(
        PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(fixture.pipeline, std::move(buildResult)));
    TEST_ASSERT_TRUE(fixture.renderingManager.upsertSegment(makeConfiguredSegment("main", fixture.selectedPaletteId)));
}

std::vector<PicoLED::Color> renderedPixels(const RenderPipeline& pipeline)
{
    const PicoLED::BuiltOutput* output = PicoLED::RenderPipelineTestAccess::outputs(pipeline).findByKey("main");
    TEST_ASSERT_NOT_NULL(output);
    const lw::PixelView<PicoLED::Color>* pixels = output->pixelsOrNull();
    TEST_ASSERT_NOT_NULL(pixels);

    std::vector<PicoLED::Color> result(pixels->size());
    for (std::size_t index = 0; index < pixels->size(); ++index)
    {
        result[index] = (*pixels)[index];
    }

    return result;
}

PicoLED::RuntimePaletteHandle buildResolvedPalette(std::span<const PaletteDefinitionConfig> palettes,
                                                   std::string_view paletteId)
{
    if (palettes.empty())
    {
        return nullptr;
    }

    const PaletteDefinitionConfig* fallback = &palettes.front();
    const PaletteDefinitionConfig* selected = nullptr;

    for (const PaletteDefinitionConfig& palette : palettes)
    {
        if (palette.id == FallbackPaletteId)
        {
            fallback = &palette;
        }

        if (palette.id == paletteId)
        {
            selected = &palette;
        }
    }

    return PicoLED::buildRuntimePaletteFromDefinition(selected == nullptr ? *fallback : *selected);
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
    PipelineFixture fixture("aurora");
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 3);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));

    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(fixture.paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    std::vector<PicoLED::Color> expected(3);
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, 0, expected));

    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
{
    PipelineFixture fixture("missing-palette");
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));

    PicoLED::RuntimePaletteHandle fallback = buildResolvedPalette(fixture.paletteManager.palettes(), "missing-palette");
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<PicoLED::Color> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, 0, expected));

    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_uses_generator_backed_palette_across_successive_frames()
{
    PipelineFixture fixture("cycle");
    writeGeneratorCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 4);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    const std::vector<PicoLED::Color> before = renderedPixels(fixture.pipeline);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<PicoLED::Color> after = renderedPixels(fixture.pipeline);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_selected_palette_after_palette_edit()
{
    PipelineFixture fixture("aurora");
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    const std::vector<PicoLED::Color> before = renderedPixels(fixture.pipeline);

    const PaletteDefinitionConfig updatedAurora =
        makeStopPalette("aurora", "Aurora Updated", 10.0, "0,FF0000|255,00FF00");
    TEST_ASSERT_TRUE(fixture.paletteManager.upsertPalette(updatedAurora));

    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<PicoLED::Color> after = renderedPixels(fixture.pipeline);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_removed_palette_to_fallback()
{
    PipelineFixture fixture("aurora");
    writeDefaultCatalog(fixture.hostFs);
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(fixture.pipeline.loop(0));
    TEST_ASSERT_TRUE(fixture.paletteManager.removePalette("aurora"));

    PicoLED::RuntimePaletteHandle fallback = buildResolvedPalette(fixture.paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<PicoLED::Color> expected(2);
    TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, 0, expected));

    TEST_ASSERT_TRUE(fixture.pipeline.loop(16));
    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);

    TEST_ASSERT_TRUE(actual == expected);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_sampling_samples_static_palette_by_id);
    RUN_TEST(test_palette_sampling_missing_palette_id_uses_resolved_fallback);
    RUN_TEST(test_palette_sampling_uses_generator_backed_palette_across_successive_frames);
    RUN_TEST(test_palette_binding_rebinds_selected_palette_after_palette_edit);
    RUN_TEST(test_palette_binding_rebinds_removed_palette_to_fallback);
    return UNITY_END();
}