#include "../support/include/ConsolidatedNativeSuite.h"

#include <array>
#include <vector>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/RenderingManager.h"
#include "render/EffectParameters.h"
#include "render/EffectsHelper.h"
#include "render/FillEffect.h"
#include "render/OutputFactory.h"
#include "render/PaletteDefinitions.h"
#include "platform/native/InMemoryRenderCommandQueue.h"
#include "render/RenderPipeline.h"
#include "TestPaletteFactories.h"
#include "HostFsFixture.h"
#include "RenderPipelineTestAccess.h"

using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::OutputFactory;
using PicoLED::PaletteCatalogStore;
using PicoLED::RenderingManager;
using PicoLED::RenderPipeline;
using PicoLED::Test::HostFsFixture;

namespace
{

static constexpr std::string_view RandomCyclePaletteId = "lw.random-cycle";

std::string makeStaticPaletteStops()
{
    return PicoLED::makeFullRangeStopPaletteSource("000033", "00FFCC");
}

PicoLED::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return PicoLED::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

std::string makePaletteSourceForSelection(std::string_view selection)
{
    if (selection == "aurora")
    {
        return makeStaticPaletteStops();
    }

    if (selection == "cycle")
    {
        return std::string(RandomCyclePaletteId);
    }

    return {};
}

PicoLED::RuntimePaletteHandle buildPaletteFromSource(std::string_view source)
{
    if (PicoLED::paletteSourceLooksLikeStops(source))
    {
        return PicoLED::Test::makeStopPalette(source);
    }

    if (source == RandomCyclePaletteId)
    {
        return PicoLED::Test::makeRandomCyclePaletteFactory(4, 1234, 8)();
    }

    return nullptr;
}

class FakePixelBus : public lw::IPixelBus<PicoLED::Color>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override {}

    [[nodiscard]] bool isReadyToUpdate() const override { return true; }

    void setBrightness(const BrightnessType brightness) override { brightness_ = brightness; }

    [[nodiscard]] BrightnessType brightness() const override { return brightness_; }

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
    BrightnessType brightness_ = std::numeric_limits<BrightnessType>::max();
};

struct PipelineFixture
{
    explicit PipelineFixture(std::string selectedPaletteSource)
        : configurationManager(hostFs.filesystem(), hostFs.configRoot().c_str()), paletteManager(),
          renderingManager(configurationManager), outputFactory(),
          pipeline(renderCommandQueue, outputFactory, nullptr, &paletteManager),
          selectedPaletteSource(std::move(selectedPaletteSource))
    {
        renderingManager.bindRenderCommandQueue(renderCommandQueue);
    }

    HostFsFixture hostFs;
    ConfigurationManager configurationManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager;
    InMemoryRenderCommandQueue renderCommandQueue{};
    OutputFactory outputFactory;
    RenderPipeline pipeline;
    std::string selectedPaletteSource;
};

ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteSource)
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::move(key);
    segment.paletteSource = std::move(paletteSource);
    return segment;
}

void initializePipelineFixture(PipelineFixture& fixture, const uint32_t length)
{
    TEST_ASSERT_TRUE(fixture.configurationManager.begin());
    TEST_ASSERT_TRUE(fixture.paletteManager.begin());
    TEST_ASSERT_TRUE(fixture.renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(length);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(fixture.pipeline, "main", std::move(bus)));
    TEST_ASSERT_TRUE(
        fixture.renderingManager.upsertSegment(makeConfiguredSegment("main", fixture.selectedPaletteSource)));
}

std::vector<PicoLED::Color> renderedPixels(const RenderPipeline& pipeline)
{
    const lw::IPixelBus<PicoLED::Color>* bus = PicoLED::RenderPipelineTestAccess::findOutputBus(pipeline, "main");
    TEST_ASSERT_NOT_NULL(bus);
    const lw::PixelView<PicoLED::Color>& pixels = bus->pixels();

    std::vector<PicoLED::Color> result(pixels.size());
    for (std::size_t index = 0; index < pixels.size(); ++index)
    {
        result[index] = pixels[index];
    }

    return result;
}

bool loopAfterQueueDrain(RenderPipeline& pipeline)
{
    const bool firstLoopRendered = pipeline.loop();
    return firstLoopRendered || pipeline.loop();
}

} // namespace

void test_palette_sampling_samples_static_palette_by_id()
{
    PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
    initializePipelineFixture(fixture, 3);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));

    PicoLED::RuntimePaletteHandle aurora = buildPaletteFromSource(makePaletteSourceForSelection("aurora"));
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    std::vector<PicoLED::Color> expected(3);
    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(1U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, phaseIndex, expected));

    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
{
    PipelineFixture fixture({});
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));

    const std::string fallbackSource = PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF");
    PicoLED::RuntimePaletteHandle fallback = buildPaletteFromSource(fallbackSource);
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<PicoLED::Color> expected(2);
    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(1U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, phaseIndex, expected, options));

    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);
    TEST_ASSERT_TRUE(actual == expected);
}

void test_palette_sampling_uses_generator_backed_palette_across_successive_frames()
{
    PipelineFixture fixture(makePaletteSourceForSelection("cycle"));
    initializePipelineFixture(fixture, 4);

    std::vector<PicoLED::RenderEffectParameterDto> parameters;
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "scroll_rate", .value = int32_t{0}});
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "palette_step", .value = int32_t{8}});
    TEST_ASSERT_TRUE(fixture.renderingManager.setSegmentEffectStage(
        "main", 0U, PicoLED::makeConfiguredRenderEffectStage("", parameters)));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    const std::vector<PicoLED::Color> before = renderedPixels(fixture.pipeline);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    const std::vector<PicoLED::Color> after = renderedPixels(fixture.pipeline);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_selected_palette_after_palette_edit()
{
    PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    const std::vector<PicoLED::Color> before = renderedPixels(fixture.pipeline);

    const std::string updatedSource = PicoLED::makeFullRangeStopPaletteSource("FF0000", "00FF00");
    TEST_ASSERT_TRUE(fixture.renderingManager.setSegmentPalette("main", updatedSource));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    const std::vector<PicoLED::Color> after = renderedPixels(fixture.pipeline);

    TEST_ASSERT_FALSE(before == after);
}

void test_palette_binding_rebinds_removed_palette_to_fallback()
{
    PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
    initializePipelineFixture(fixture, 2);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    TEST_ASSERT_TRUE(fixture.renderingManager.setSegmentPalette("main", {}));

    const std::string fallbackSource = PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF");
    PicoLED::RuntimePaletteHandle fallback = buildPaletteFromSource(fallbackSource);
    TEST_ASSERT_TRUE(static_cast<bool>(fallback));
    std::vector<PicoLED::Color> expected(2);
    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(3U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    lw::colors::palettes::PaletteSampleOptions<PicoLED::Color> options;
    options.wrapMode = lw::colors::palettes::WrapMode::Circular;
    options.blendMode = lw::colors::palettes::BlendMode::Linear;
    TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, phaseIndex, expected, options));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
    const std::vector<PicoLED::Color> actual = renderedPixels(fixture.pipeline);

    TEST_ASSERT_TRUE(actual == expected);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_sampling_samples_static_palette_by_id);
    RUN_TEST(test_palette_sampling_missing_palette_id_uses_resolved_fallback);
    RUN_TEST(test_palette_sampling_uses_generator_backed_palette_across_successive_frames);
    RUN_TEST(test_palette_binding_rebinds_selected_palette_after_palette_edit);
    RUN_TEST(test_palette_binding_rebinds_removed_palette_to_fallback);
    return UNITY_END();
}

int run_test_a4_palette_sampling()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}