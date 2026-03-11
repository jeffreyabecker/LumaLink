#include <unity.h>

#include <memory>
#include <fstream>
#include <vector>

#include "config/PaletteConfig.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteManager.h"
#include "output/OutputFactory.h"
#include "output/OutputManager.h"
#include "render/PaletteFillRenderer.h"
#include "render/RenderPipeline.h"

using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::IRenderFrameRenderer;
using PicoLED::OutputBuildResult;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::OutputManager;
using PicoLED::OutputSurfaceColor;
using PicoLED::PaletteManager;
using PicoLED::RenderPipeline;
using PicoLED::Render::PaletteFillRenderer;
using PicoLED::Test::HostFsFixture;

namespace lwcp = lw::colors::palettes;

namespace
{

using RuntimePalette = lwcp::Palette<PicoLED::PaletteRuntimeColor>;

class FakePixelBus : public lw::IPixelBus<OutputSurfaceColor>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override { ++showCount_; }

    [[nodiscard]] bool isReadyToUpdate() const override { return ready_; }

    lw::PixelView<OutputSurfaceColor>& pixels() override { return view_; }

    const lw::PixelView<OutputSurfaceColor>& pixels() const override { return view_; }

    void setReady(const bool ready) { ready_ = ready; }

    [[nodiscard]] uint32_t showCount() const { return showCount_; }

  private:
    [[nodiscard]] lw::PixelView<OutputSurfaceColor>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<OutputSurfaceColor>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<OutputSurfaceColor> pixels_;
    std::vector<lw::PixelView<OutputSurfaceColor>::ChunkType> chunks_;
    lw::PixelView<OutputSurfaceColor> view_;
    bool ready_ = true;
    uint32_t showCount_ = 0;
};

class CountingRenderer : public IRenderFrameRenderer
{
  public:
    explicit CountingRenderer(PicoLED::SegmentBinding segment) : segment_(std::move(segment)) {}

    [[nodiscard]] uint32_t frameIntervalMs() const override { return 10; }

    void renderFrame(const uint32_t frameNumber) override
    {
        ++renderCount;
        lastFrameNumber = frameNumber;

        auto pixels = segment_.pixels();
        TEST_ASSERT_TRUE(pixels.has_value());
        (*pixels)[0] = OutputSurfaceColor{static_cast<uint16_t>(frameNumber + 1U), 0, 0, 0, 0};
    }

    PicoLED::SegmentBinding segment_{};
    uint32_t renderCount = 0;
    uint32_t lastFrameNumber = 0;
};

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
            "id": "fallback",
            "displayName": "Fallback",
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

OutputDescriptor makeDescriptor(const char* key, const uint32_t length)
{
    OutputDescriptor descriptor;
    descriptor.kind = OutputKind::Strip;
    descriptor.key = key;
    descriptor.length = length;
    descriptor.enabled = true;
    return descriptor;
}

RuntimePalette makeRuntimePalette(const PicoLED::ResolvedPalette& palette)
{
    RuntimePalette::StorageType stops;
    stops.reserve(palette.stops.size());

    for (const PicoLED::GradientStop& stop : palette.stops)
    {
        stops.push_back(lwcp::PaletteStop<PicoLED::PaletteRuntimeColor>{stop.position, stop.color});
    }

    return RuntimePalette(std::move(stops));
}

lwcp::PaletteSampleOptions<PicoLED::PaletteRuntimeColor> defaultSampleOptions()
{
    return {};
}

std::size_t sampleResolvedPalette(const PicoLED::ResolvedPalette& palette, const std::vector<std::size_t>& indexes,
                                  std::span<OutputSurfaceColor> output)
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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_render_pipeline_renders_on_fixed_frame_cadence()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager, paletteManager);
    CountingRenderer renderer(outputManager.bindSegment("main"));
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_FALSE(pipeline.loop(5));
    TEST_ASSERT_TRUE(pipeline.loop(10));
    TEST_ASSERT_FALSE(pipeline.loop(15));
    TEST_ASSERT_TRUE(pipeline.loop(20));

    const PicoLED::RenderPipelineTelemetry telemetry = pipeline.telemetry();
    TEST_ASSERT_EQUAL_UINT32(3, renderer.renderCount);
    TEST_ASSERT_EQUAL_UINT32(2, renderer.lastFrameNumber);
    TEST_ASSERT_EQUAL_UINT32(3, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(3, telemetry.renderedFramesTotal);
    TEST_ASSERT_EQUAL_UINT32(30, telemetry.nextFrameDueAtMs);
}

void test_render_pipeline_keeps_rendering_when_output_is_busy()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* busPtr = bus.get();
    busPtr->setReady(false);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 2), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager, paletteManager);
    CountingRenderer renderer(outputManager.bindSegment("main"));
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_TRUE(pipeline.loop(10));

    const PicoLED::OutputTelemetrySnapshot outputTelemetry = outputManager.telemetry();
    TEST_ASSERT_EQUAL_UINT32(2, renderer.renderCount);
    TEST_ASSERT_EQUAL_UINT32(0, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(2, outputTelemetry.showSkippedBusyTotal);
}

void test_render_pipeline_samples_selected_static_palette_through_palette_fill_renderer()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager, paletteManager);
    PaletteFillRenderer renderer(outputManager.bindSegment("main"), paletteManager, "aurora", 10);
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));

    const std::vector<std::size_t> indexes = makePaletteIndexes(3);
    std::array<OutputSurfaceColor, 3> expected{};
    TEST_ASSERT_EQUAL_UINT32(3,
                             sampleResolvedPalette(paletteManager.resolveResolvedPalette("aurora"), indexes, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(paletteManager.resolvedPaletteVersion()),
                             pipeline.telemetry().renderAppliedStateVersion);
}

void test_render_pipeline_refreshes_generator_backed_palette_between_frames()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(4);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 4), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager, paletteManager);
    PaletteFillRenderer renderer(outputManager.bindSegment("main"), paletteManager, "rainbow", 10);
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));
    const std::array<OutputSurfaceColor, 4> firstFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                       busPtr->pixels()[3]};
    const uint32_t firstAppliedVersion = pipeline.telemetry().renderAppliedStateVersion;

    TEST_ASSERT_TRUE(pipeline.loop(10));
    const std::array<OutputSurfaceColor, 4> secondFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                        busPtr->pixels()[3]};

    TEST_ASSERT_FALSE(firstFrame == secondFrame);
    TEST_ASSERT_TRUE(pipeline.telemetry().renderAppliedStateVersion >= firstAppliedVersion);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_render_pipeline_renders_on_fixed_frame_cadence);
    RUN_TEST(test_render_pipeline_keeps_rendering_when_output_is_busy);
    RUN_TEST(test_render_pipeline_samples_selected_static_palette_through_palette_fill_renderer);
    RUN_TEST(test_render_pipeline_refreshes_generator_backed_palette_between_frames);
    return UNITY_END();
}