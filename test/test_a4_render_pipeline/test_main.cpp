#include <unity.h>

#include <memory>
#include <fstream>
#include <vector>

#include "config/SegmentConfig.h"
#include "config/PaletteConfig.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/PaletteManager.h"
#include "kernel/RenderingManager.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "render/OutputFactory.h"
#include "render/PaletteFactory.h"
#include "render/BaseEffect.h"
#include "render/RenderCommandQueue.h"
#include "render/FillEffect.h"
#include "render/RenderPipeline.h"
#include "render/RenderStateTypes.h"
#include "RenderPipelineTestAccess.h"

using PicoLED::AddSegmentRenderCommand;
using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::EffectManager;
using PicoLED::EffectsCoreModule;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::OutputBuildResult;
using PicoLED::OutputConfig;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::OutputsConfig;
using PicoLED::PaletteManager;
using PicoLED::PaletteSourceConfig;
using PicoLED::PaletteSourceKind;
using PicoLED::PixelView;
using PicoLED::RenderCommandBatch;
using PicoLED::RenderCommandType;
using PicoLED::RenderingManager;
using PicoLED::RenderPipeline;
using PicoLED::SegmentConfig;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::SetSegmentDisplayRenderCommand;
using PicoLED::Render::BaseEffect;
using PicoLED::Test::HostFsFixture;

namespace
{

static constexpr std::string_view FallbackPaletteId = "fallback";

struct RenderQueueFixture
{
    explicit RenderQueueFixture(RenderingManager& renderingManager) { renderingManager.bindRenderCommandQueue(queue); }

    InMemoryRenderCommandQueue queue{};
};

class FakePixelBus : public lw::IPixelBus<PicoLED::Color>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override { ++showCount_; }

    [[nodiscard]] bool isReadyToUpdate() const override { return ready_; }

    lw::PixelView<PicoLED::Color>& pixels() override { return view_; }

    const lw::PixelView<PicoLED::Color>& pixels() const override { return view_; }

    void setReady(const bool ready) { ready_ = ready; }

    [[nodiscard]] uint32_t showCount() const { return showCount_; }

  private:
    [[nodiscard]] lw::PixelView<PicoLED::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<PicoLED::Color>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<PicoLED::Color> pixels_;
    std::vector<lw::PixelView<PicoLED::Color>::ChunkType> chunks_;
    lw::PixelView<PicoLED::Color> view_;
    bool ready_ = true;
    uint32_t showCount_ = 0;
};

class CountingEffect : public BaseEffect
{
  public:
    explicit CountingEffect(const uint32_t defaultFrameDelayMs = 10) : BaseEffect(defaultFrameDelayMs) {}

    uint32_t renderCount = 0;
    uint32_t lastFrameNumber = 0;

  protected:
    uint32_t renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&, const uint32_t frameNumber) override
    {
        ++renderCount;
        lastFrameNumber = frameNumber;

        if (pixels.size() != 0)
        {
            pixels[0] = PicoLED::Color{static_cast<uint16_t>(frameNumber + 1U), 0, 0, 0, 0};
        }

        return defaultFrameDelayMs();
    }
};

class LifecycleTrackingEffect : public BaseEffect
{
  public:
    explicit LifecycleTrackingEffect(const uint32_t defaultFrameDelayMs) : BaseEffect(defaultFrameDelayMs) {}

    uint32_t beginCalls = 0;
    uint32_t renderCalls = 0;
    uint32_t lastRenderedFrameNumber = 0;
    uint32_t lastRenderedLength = 0;
    uint32_t lastReturnedFrameDelayMs = 0;

  protected:
    void onBegin(PixelView&, PicoLED::RuntimePaletteInterface&) override { ++beginCalls; }

    uint32_t renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&, const uint32_t frameNumber) override
    {
        ++renderCalls;
        lastRenderedFrameNumber = frameNumber;
        lastRenderedLength = static_cast<uint32_t>(pixels.size());

        if (pixels.size() != 0)
        {
            pixels[0] = PicoLED::Color{static_cast<uint16_t>(frameNumber + 1U), 0, 0, 0, 0};
        }

        lastReturnedFrameDelayMs = defaultFrameDelayMs();
        return lastReturnedFrameDelayMs;
    }
};

class SolidColorEffect : public BaseEffect
{
  public:
    SolidColorEffect(const PicoLED::Color color, const uint32_t defaultFrameDelayMs = 16)
        : BaseEffect(defaultFrameDelayMs), color_(color)
    {
    }

  protected:
    uint32_t renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&, const uint32_t) override
    {
        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = color_;
        }

        return defaultFrameDelayMs();
    }

  private:
    PicoLED::Color color_{};
};

ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteId, std::string effectId = "")
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::move(key);
    if (!paletteId.empty())
    {
        segment.paletteSource.kind = paletteId == "rainbow" ? PaletteSourceKind::Generator : PaletteSourceKind::Stops;
        if (segment.paletteSource.kind == PaletteSourceKind::Generator)
        {
            segment.paletteSource.generatorId = "lw.rainbow";
            segment.paletteSource.params = {{"stopCount", "4"},
                                            {"saturation", "1.0"},
                                            {"brightness", "1.0"},
                                            {"hueOffset", "0"},
                                            {"updateStep", "1"}};
            segment.paletteSource.hasGeneratorField = true;
            segment.paletteSource.hasParamsField = true;
            segment.paletteSource.hasParamsObject = true;
        }
        else
        {
            segment.paletteSource.stops = paletteId == "aurora" ? "0,000033|255,00FFCC" : "0,000000|255,FFFFFF";
            segment.paletteSource.hasStopsField = true;
        }
    }
    segment.effectAssignment.requestedEffectId = std::move(effectId);
    return segment;
}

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

SegmentConfig makeSegmentTopologyConfig(const char* key, const char* outputKey, const uint32_t start,
                                        const uint32_t length)
{
    SegmentConfig segmentConfig;
    segmentConfig.segments.push_back(SegmentDefinitionConfig{
        .title = key,
        .key = key,
        .runs = {SegmentRunConfig{.outputKey = outputKey, .physicalStart = start, .physicalLength = length}},
    });
    return segmentConfig;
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

OutputsConfig makeOutputsConfig(const char* key, const uint32_t length)
{
    OutputsConfig outputsConfig;
    PicoLED::StripOutputConfig strip;
    strip.key = key;
    strip.length = length;
    strip.pin = 2;
    outputsConfig.outputs.emplace_back(OutputKind::Strip, strip);
    return outputsConfig;
}

PicoLED::Render::EffectRegistration makeEffectRegistration(const char* effectId,
                                                           PicoLED::Render::EffectInstanceFactory factory)
{
    PicoLED::Render::EffectRegistration registration;
    registration.id = effectId;
    registration.displayName = effectId;
    registration.sourceModule = "test.render-pipeline";
    registration.description = effectId;
    registration.factory = std::move(factory);
    return registration;
}

PicoLED::RuntimePaletteHandle buildResolvedPalette(std::span<const PicoLED::PaletteDefinitionConfig> palettes,
                                                   std::string_view paletteId)
{
    if (palettes.empty())
    {
        return nullptr;
    }

    const PicoLED::PaletteDefinitionConfig* fallback = &palettes.front();
    const PicoLED::PaletteDefinitionConfig* selected = nullptr;

    for (const PicoLED::PaletteDefinitionConfig& palette : palettes)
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

void test_render_pipeline_renders_on_fixed_frame_cadence()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));

    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_FALSE(pipeline.loop(5));
    TEST_ASSERT_TRUE(pipeline.loop(10));
    TEST_ASSERT_FALSE(pipeline.loop(15));
    TEST_ASSERT_TRUE(pipeline.loop(20));

    const PicoLED::RenderPipelineTelemetry telemetry = pipeline.telemetry();
    TEST_ASSERT_EQUAL_UINT32(3, countingEffectPtr->renderCount);
    TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->lastFrameNumber);
    TEST_ASSERT_EQUAL_UINT32(3, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(3, telemetry.renderedFramesTotal);
    TEST_ASSERT_EQUAL_UINT32(3, pipeline.appliedState().renderedFramesTotal);
    TEST_ASSERT_EQUAL_UINT32(30, telemetry.nextFrameDueAtMs);
}

void test_render_pipeline_renders_multiple_registered_segments_in_parallel()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto mainBus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* mainBusPtr = mainBus.get();
    auto accentBus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* accentBusPtr = accentBus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 2), std::move(mainBus)));
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("accent", 2), std::move(accentBus)));

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "main-solid", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{1000, 0, 0, 0, 0}, 10); })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "accent-solid", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{0, 2000, 0, 0, 0}, 20); })));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "main-solid")));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("accent", "aurora", "accent-solid")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));

    const PicoLED::Color mainColor{1000, 0, 0, 0, 0};
    const PicoLED::Color accentColor{0, 2000, 0, 0, 0};
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == mainColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[1] == accentColor);

    TEST_ASSERT_TRUE(pipeline.loop(10));
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
    TEST_ASSERT_EQUAL_UINT32(20, pipeline.telemetry().nextFrameDueAtMs);
}

void test_render_pipeline_keeps_rendering_when_output_is_busy()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* busPtr = bus.get();
    busPtr->setReady(false);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 2), std::move(bus)));
    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_TRUE(pipeline.loop(10));

    TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->renderCount);
    TEST_ASSERT_EQUAL_UINT32(0, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(2, pipeline.telemetry().showSkippedBusyTotal);
}

void test_render_pipeline_samples_selected_static_palette_through_default_effect()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));
    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));

    std::array<PicoLED::Color, 3> expected{};
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, 0, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_refreshes_generator_backed_palette_between_frames()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(4);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 4), std::move(bus)));
    TEST_ASSERT_TRUE(effectManager.registerEffect(
        makeEffectRegistration("default-10", []() { return std::make_unique<PicoLED::Render::FillEffect>(10); })));
    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "rainbow", "default-10")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));
    const std::array<PicoLED::Color, 4> firstFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                   busPtr->pixels()[3]};

    TEST_ASSERT_TRUE(pipeline.loop(10));
    const std::array<PicoLED::Color, 4> secondFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                    busPtr->pixels()[3]};

    TEST_ASSERT_FALSE(firstFrame == secondFrame);
}

void test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "solid-red", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{65535, 0, 0, 0, 0}, 10); })));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "solid-red")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));
    TEST_ASSERT_TRUE(pipeline.loop(0));

    const PicoLED::Color red{65535, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == red);

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("main", ""));
    TEST_ASSERT_TRUE(pipeline.loop(10));

    std::vector<PicoLED::Color> expected(3);
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    aurora->update(1);
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, 0, expected));

    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_records_missing_effect_fallback_in_applied_assignment_state()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "effects.missing")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));

    const PicoLED::AppliedRenderEffectAssignmentState& assignment =
        pipeline.appliedState().segments[0].effectAssignment;
    TEST_ASSERT_TRUE(assignment.usingFallback);
    TEST_ASSERT_FALSE(assignment.requestedEffectAvailable);
    TEST_ASSERT_EQUAL_STRING("effects.missing", assignment.configured.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("render.default", assignment.resolvedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("render.pipeline", assignment.resolvedSourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("missing-effect", assignment.fallbackReason.c_str());

    std::array<PicoLED::Color, 3> expected{};
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, 0, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_prefers_registered_effects_core_fallback_when_available()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));

    PicoLED::Render::EffectRegistration fallbackRegistration;
    fallbackRegistration.id = std::string(EffectsCoreModule::DefaultEffectId);
    fallbackRegistration.displayName = "Default";
    fallbackRegistration.sourceModule = std::string(EffectsCoreModule::ModuleName);
    fallbackRegistration.description = "Registered fallback";
    fallbackRegistration.factory = []()
    { return std::make_unique<SolidColorEffect>(PicoLED::Color{65535, 0, 0, 0, 0}, 10); };
    TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(fallbackRegistration)));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "effects.missing")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));

    const PicoLED::AppliedRenderEffectAssignmentState& assignment =
        pipeline.appliedState().segments[0].effectAssignment;
    TEST_ASSERT_TRUE(assignment.usingFallback);
    TEST_ASSERT_EQUAL_STRING(EffectsCoreModule::DefaultEffectId.data(), assignment.resolvedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING(EffectsCoreModule::ModuleName.data(), assignment.resolvedSourceModule.c_str());

    const PicoLED::Color red{65535, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == red);
}

void test_render_pipeline_switches_effect_instances_when_selection_changes()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(2);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 2), std::move(bus)));

    CountingEffect* effectAPtr = nullptr;
    CountingEffect* effectBPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("count-a",
                                                                         [&effectAPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             effectAPtr = effect.get();
                                                                             return effect;
                                                                         })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("count-b",
                                                                         [&effectBPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             effectBPtr = effect.get();
                                                                             return effect;
                                                                         })));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "count-a")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_NOT_NULL(effectAPtr);
    TEST_ASSERT_EQUAL_UINT32(1, effectAPtr->renderCount);
    const CountingEffect* firstEffectInstance = effectAPtr;

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("main", "count-b"));
    TEST_ASSERT_TRUE(pipeline.loop(10));

    TEST_ASSERT_NOT_NULL(effectBPtr);
    TEST_ASSERT_TRUE(firstEffectInstance != effectBPtr);
    TEST_ASSERT_EQUAL_UINT32(1, effectBPtr->renderCount);
    TEST_ASSERT_EQUAL_STRING("count-b", pipeline.appliedState().segments[0].effectAssignment.resolvedEffectId.c_str());
    TEST_ASSERT_FALSE(pipeline.appliedState().segments[0].effectAssignment.usingFallback);
}

void test_rendering_manager_publishes_related_segment_mutations_as_single_batch()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

    renderQueue.queue.clear();

    std::vector<PicoLED::RenderEffectParameterDto> parameters;
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "speed", .value = int32_t{42}});

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("main", "effects.custom", parameters));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(renderQueue.queue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffect),
                            static_cast<uint8_t>(commands[0]->typeCode()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectParameters),
                            static_cast<uint8_t>(commands[1]->typeCode()));

    const auto* effectCommand = static_cast<const PicoLED::SetSegmentEffectRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_STRING("main", effectCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.custom", effectCommand->effectId.c_str());

    const auto* parametersCommand =
        static_cast<const PicoLED::SetSegmentEffectParametersRenderCommand*>(commands[1].get());
    TEST_ASSERT_EQUAL_STRING("main", parametersCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(parametersCommand->effectParameters.size()));
    TEST_ASSERT_EQUAL_STRING("speed", parametersCommand->effectParameters[0].id.c_str());
    TEST_ASSERT_FALSE(renderQueue.queue.tryDequeue(commands));
}

void test_rendering_manager_emits_self_sufficient_runtime_mutation_commands()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig("main", 4)));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentTopologyConfig("front", "main", 1, 3)));

    renderQueue.queue.clear();

    const ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("front", "aurora", "effects.demo");
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
    TEST_ASSERT_TRUE(renderQueue.queue.count() >= 1U);

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_TRUE(static_cast<uint32_t>(commands.size()) >= 1U);

    const AddSegmentRenderCommand* addSegmentCommand = nullptr;
    const PicoLED::SetSegmentPaletteRenderCommand* paletteCommand = nullptr;
    const PicoLED::SetSegmentEffectRenderCommand* effectCommand = nullptr;
    const PicoLED::SetSegmentEffectParametersRenderCommand* effectParametersCommand = nullptr;

    for (const auto& command : commands)
    {
        switch (command->typeCode())
        {
            case RenderCommandType::AddSegment:
                addSegmentCommand = static_cast<const AddSegmentRenderCommand*>(command.get());
                break;

            case RenderCommandType::SetSegmentPalette:
                paletteCommand = static_cast<const PicoLED::SetSegmentPaletteRenderCommand*>(command.get());
                break;

            case RenderCommandType::SetSegmentEffect:
                effectCommand = static_cast<const PicoLED::SetSegmentEffectRenderCommand*>(command.get());
                break;

            case RenderCommandType::SetSegmentEffectParameters:
                effectParametersCommand =
                    static_cast<const PicoLED::SetSegmentEffectParametersRenderCommand*>(command.get());
                break;

            default:
                break;
        }
    }

    if (addSegmentCommand != nullptr)
    {
        TEST_ASSERT_EQUAL_STRING("front", addSegmentCommand->configuredSegment.segmentKey.c_str());
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(configuredSegment.renderMode),
                                static_cast<uint8_t>(addSegmentCommand->configuredSegment.renderMode));
        TEST_ASSERT_TRUE(addSegmentCommand->configuredSegment.paletteSource == configuredSegment.paletteSource);
        TEST_ASSERT_EQUAL_STRING("effects.demo",
                                 addSegmentCommand->configuredSegment.effectAssignment.requestedEffectId.c_str());
        TEST_ASSERT_TRUE(addSegmentCommand->segmentDefinition.has_value());
        TEST_ASSERT_EQUAL_STRING("front", addSegmentCommand->segmentDefinition->key.c_str());
        TEST_ASSERT_EQUAL_UINT32(1, addSegmentCommand->mappingGeneration);
    }
    else
    {
        TEST_ASSERT_NOT_NULL(paletteCommand);
        TEST_ASSERT_NOT_NULL(effectCommand);
        TEST_ASSERT_NOT_NULL(effectParametersCommand);
        TEST_ASSERT_EQUAL_STRING("front", paletteCommand->segmentKey.c_str());
        TEST_ASSERT_TRUE(paletteCommand->paletteSource == configuredSegment.paletteSource);
        TEST_ASSERT_EQUAL_STRING("front", effectCommand->segmentKey.c_str());
        TEST_ASSERT_EQUAL_STRING("effects.demo", effectCommand->effectId.c_str());
        TEST_ASSERT_EQUAL_STRING("front", effectParametersCommand->segmentKey.c_str());
    }

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{1, 2, 3, 0, 0},
        PicoLED::Color{4, 5, 6, 0, 0},
        PicoLED::Color{7, 8, 9, 0, 0},
    };

    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("front", colors));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentDisplay),
                            static_cast<uint8_t>(commands[0]->typeCode()));

    const auto* displayCommand = static_cast<const SetSegmentDisplayRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_STRING("front", displayCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(colors.size()),
                             static_cast<uint32_t>(displayCommand->colors.size()));
    TEST_ASSERT_TRUE(displayCommand->colors == colors);
}

void test_render_pipeline_builds_runtime_segments_beside_legacy_mirror_state()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(4);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 4), std::move(bus)));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue, &effectManager);
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig("main", 4)));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentTopologyConfig("front", "main", 1, 3)));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("front", "aurora", "")));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    TEST_ASSERT_TRUE(pipeline.loop(0));

    const auto& runtimeSegments = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegments.size()));

    const auto iterator = runtimeSegments.find("front");
    TEST_ASSERT_TRUE(iterator != runtimeSegments.end());
    TEST_ASSERT_EQUAL_STRING("front", iterator->second.segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PicoLED::SegmentRenderMode::Effect),
                            static_cast<uint8_t>(iterator->second.renderMode));
    TEST_ASSERT_TRUE(static_cast<bool>(iterator->second.palette));
    TEST_ASSERT_TRUE(iterator->second.instance != nullptr);
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(iterator->second.pixels.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(pipeline.appliedState().segments.size()));
}

void test_render_pipeline_consumes_external_display_during_queue_drain()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig("main", 4)));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentTopologyConfig("front", "main", 0, 3)));

    ConfiguredRenderSegmentState externalSegment = makeConfiguredSegment("front", "aurora", "");
    externalSegment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(externalSegment));

    auto bus = std::make_unique<FakePixelBus>(4);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 4), std::move(bus)));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{10, 20, 30, 0, 0},
        PicoLED::Color{40, 50, 60, 0, 0},
        PicoLED::Color{70, 80, 90, 0, 0},
    };

    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("front", colors));
    TEST_ASSERT_TRUE(pipeline.loop(0));

    TEST_ASSERT_TRUE(busPtr->pixels()[0] == colors[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == colors[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == colors[2]);
    TEST_ASSERT_TRUE(busPtr->pixels()[3] == PicoLED::Color{});
    TEST_ASSERT_EQUAL_UINT32(1, busPtr->showCount());
    TEST_ASSERT_FALSE(pipeline.appliedState().segments[0].externalDisplayPending);
    TEST_ASSERT_TRUE(pipeline.appliedState().segments[0].externalDisplayBuffer.empty());

    const auto& runtimeSegments = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline);
    const auto iterator = runtimeSegments.find("front");
    TEST_ASSERT_TRUE(iterator != runtimeSegments.end());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PicoLED::SegmentRenderMode::External),
                            static_cast<uint8_t>(iterator->second.renderMode));
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(iterator->second.pixels.size()));
}

void test_render_pipeline_reconciles_topology_backed_default_segment_state_from_rendering_manager()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig("main", 3)));
    renderQueue.queue.clear();

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));

    RenderPipeline pipeline(renderingManager, paletteManager, renderQueue.queue);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputsBuildResult(pipeline, std::move(buildResult)));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentTopologyConfig("main", "main", 0, 3)));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("main", makeConfiguredSegment("main", "aurora").paletteSource));
    TEST_ASSERT_TRUE(pipeline.loop(0));

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(pipeline.appliedState().segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", pipeline.appliedState().segments[0].segmentKey.c_str());
    TEST_ASSERT_TRUE(pipeline.appliedState().segments[0].selectedPaletteSource ==
                     makeConfiguredSegment("main", "aurora").paletteSource);

    std::array<PicoLED::Color, 3> expected{};
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, 0, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_base_effect_keeps_timing_separate_from_runtime_state()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    PaletteManager paletteManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    std::array<PicoLED::Color, 2> firstPixels{};
    std::array<lw::PixelView<PicoLED::Color>::ChunkType, 1> firstChunks{{{firstPixels.data(), firstPixels.size()}}};
    lw::PixelView<PicoLED::Color> firstView(
        std::span<lw::PixelView<PicoLED::Color>::ChunkType>(firstChunks.data(), firstChunks.size()));
    PicoLED::RuntimePaletteHandle palette = buildResolvedPalette(paletteManager.palettes(), "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(palette));

    LifecycleTrackingEffect effect(10);

    const uint32_t firstFrameDelayMs = effect.render(firstView, *palette, 0);

    TEST_ASSERT_EQUAL_UINT32(10, firstFrameDelayMs);
    TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(1, effect.renderCalls);
    TEST_ASSERT_EQUAL_UINT32(0, effect.lastRenderedFrameNumber);
    TEST_ASSERT_EQUAL_UINT32(2, effect.lastRenderedLength);
    TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedFrameDelayMs);

    std::array<PicoLED::Color, 5> secondPixels{};
    std::array<lw::PixelView<PicoLED::Color>::ChunkType, 1> secondChunks{{{secondPixels.data(), secondPixels.size()}}};
    lw::PixelView<PicoLED::Color> secondView(
        std::span<lw::PixelView<PicoLED::Color>::ChunkType>(secondChunks.data(), secondChunks.size()));

    const uint32_t secondFrameDelayMs = effect.render(secondView, *palette, 1);

    TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(2, effect.renderCalls);
    TEST_ASSERT_EQUAL_UINT32(1, effect.lastRenderedFrameNumber);
    TEST_ASSERT_EQUAL_UINT32(5, effect.lastRenderedLength);
    TEST_ASSERT_EQUAL_UINT32(10, secondFrameDelayMs);
    TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedFrameDelayMs);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_render_pipeline_renders_on_fixed_frame_cadence);
    RUN_TEST(test_render_pipeline_renders_multiple_registered_segments_in_parallel);
    RUN_TEST(test_render_pipeline_keeps_rendering_when_output_is_busy);
    RUN_TEST(test_render_pipeline_samples_selected_static_palette_through_default_effect);
    RUN_TEST(test_render_pipeline_refreshes_generator_backed_palette_between_frames);
    RUN_TEST(test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset);
    RUN_TEST(test_render_pipeline_records_missing_effect_fallback_in_applied_assignment_state);
    RUN_TEST(test_render_pipeline_prefers_registered_effects_core_fallback_when_available);
    RUN_TEST(test_render_pipeline_switches_effect_instances_when_selection_changes);
    RUN_TEST(test_rendering_manager_publishes_related_segment_mutations_as_single_batch);
    RUN_TEST(test_rendering_manager_emits_self_sufficient_runtime_mutation_commands);
    RUN_TEST(test_render_pipeline_builds_runtime_segments_beside_legacy_mirror_state);
    RUN_TEST(test_render_pipeline_consumes_external_display_during_queue_drain);
    RUN_TEST(test_render_pipeline_reconciles_topology_backed_default_segment_state_from_rendering_manager);
    RUN_TEST(test_base_effect_keeps_timing_separate_from_runtime_state);
    return UNITY_END();
}