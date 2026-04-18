#include "ConsolidatedNativeSuite.h"

#include <array>
#include <vector>

#include <unity.h>

#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "Logger.h"
#include "RenderingManager.h"
#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "NativeThreadSafeQueue.h"
#include "render/RenderPipeline.h"
#include "BuiltInPaletteModuleSupport.h"
#include "TestPaletteFactories.h"
#include "HostFsFixture.h"
#include "RenderPipelineTestAccess.h"

using lumalink::ConfigurationManager;
using lumalink::ConfiguredRenderSegmentState;
using lumalink::Logger;
using lumalink::NativeThreadSafeQueue;
using lumalink::RenderingManager;
using lumalink::RenderPipeline;
using lumalink::test::HostFsFixture;

namespace
{

void test_compute_tick_palette_phase_index_is_stable_for_zero_rate()
{
    const lumalink::effects::rendering_rate_t zeroRate = lumalink::effects::rendering_rate_t::zero();
    static constexpr uint16_t PhaseOffsetFraction = 32768U;
    static constexpr size_t paletteDomainSize = static_cast<size_t>(lumalink::PaletteDomainMaxIndex) + 1U;
    const size_t expectedPhase =
        (static_cast<uint64_t>(PhaseOffsetFraction) * static_cast<uint64_t>(paletteDomainSize - 1U) + 32767ULL) /
        65535ULL;

    const size_t firstPhase = lumalink::effects::computeTickPalettePhaseIndex(
        lumalink::render::EffectRenderingContext{.renderSequence = 0U, .tickIndex = 0U, .millisecondsPerTick = 16U},
        zeroRate, PhaseOffsetFraction);
    const size_t secondPhase = lumalink::effects::computeTickPalettePhaseIndex(
        lumalink::render::EffectRenderingContext{.renderSequence = 41U, .tickIndex = 1U, .millisecondsPerTick = 25U},
        zeroRate, PhaseOffsetFraction);
    const size_t thirdPhase = lumalink::effects::computeTickPalettePhaseIndex(
        lumalink::render::EffectRenderingContext{.renderSequence = 999U,
                                                 .tickIndex = 123456U,
                                                 .millisecondsPerTick = 1U},
        zeroRate, PhaseOffsetFraction);

    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(expectedPhase), static_cast<uint32_t>(firstPhase));
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(firstPhase), static_cast<uint32_t>(secondPhase));
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(firstPhase), static_cast<uint32_t>(thirdPhase));
}

// static constexpr std::string_view RandomCyclePaletteId = "lw.random-cycle";

// std::string makeStaticPaletteStops()
// {
//     return lumalink::makeFullRangeStopPaletteSource("000033", "00FFCC");
// }

// lumalink::render::EffectRenderingContext
// makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
// {
//     const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
//     return lumalink::render::EffectRenderingContext{
//         .renderSequence = renderSequence,
//         .tickIndex = positionUnits / quantum,
//     };
// }

// std::string makePaletteSourceForSelection(std::string_view selection)
// {
//     if (selection == "aurora")
//     {
//         return makeStaticPaletteStops();
//     }

//     if (selection == "cycle")
//     {
//         return std::string(RandomCyclePaletteId);
//     }

//     return {};
// }

// lumalink::RuntimePaletteHandle buildPaletteFromSource(std::string_view source)
// {
//     if (lumalink::paletteSourceLooksLikeStops(source))
//     {
//         return lumalink::test::makeStopPalette(source);
//     }

//     if (source == RandomCyclePaletteId)
//     {
//         return lumalink::test::makeRandomCyclePaletteFactory(4, 1234, 8)();
//     }

//     return nullptr;
// }

// class FakePixelBus : public lw::IPixelBus<lw::Color>
// {
//   public:
//     explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

//     void begin() override {}

//     void show() override {}

//      bool isReadyToUpdate() const override { return true; }

//     void setBrightness(const BrightnessType brightness) override { brightness_ = brightness; }

//      BrightnessType brightness() const override { return brightness_; }

//     lw::PixelView<lw::Color>& pixels() override { return view_; }

//     const lw::PixelView<lw::Color>& pixels() const override { return view_; }

//   private:
//      lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

//      std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan()
//     {
//         return {chunks_.data(), chunks_.size()};
//     }

//     std::vector<lw::Color> pixels_;
//     std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_;
//     lw::PixelView<lw::Color> view_;
//     BrightnessType brightness_ = std::numeric_limits<BrightnessType>::max();
// };

// struct PipelineFixture
// {
//     explicit PipelineFixture(std::string selectedPaletteSource)
//         : configurationManager(hostFs.filesystem(), hostFs.configRoot().c_str()), paletteManager(),
//           effectManager(), renderingManager(configurationManager), outputFactory(),
//           pipeline(renderCommandQueue, outputFactory, effectManager, paletteManager, &logger),
//           selectedPaletteSource(std::move(selectedPaletteSource))
//     {
//         renderingManager.bindRenderCommandQueue(renderCommandQueue);
//     }

//     HostFsFixture hostFs;
//     ConfigurationManager configurationManager;
//     CatalogManager catalogManager;
//     CatalogManager effectCatalogManager;
//     RenderingManager renderingManager;
//     NativeThreadSafeQueue<lumalink::RenderCommandBatch> renderCommandQueue{};
//     OutputFactory outputFactory;
//     Logger logger;
//     RenderPipeline pipeline;
//     std::string selectedPaletteSource;
// };

// ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteSource)
// {
//     ConfiguredRenderSegmentState segment;
//     segment.segmentKey = std::move(key);
//     segment.paletteSource = std::move(paletteSource);
//     return segment;
// }

// ConfiguredRenderSegmentState requireConfiguredSegment(const RenderingManager& renderingManager,
//                                                      const std::string_view segmentKey)
// {
//     const auto configuredSegments = renderingManager.configuredSegments();
//     const auto iterator = std::find_if(configuredSegments.begin(), configuredSegments.end(),
//                                        [segmentKey](const ConfiguredRenderSegmentState& segment)
//                                        { return segment.segmentKey == segmentKey; });
//     TEST_ASSERT_TRUE(iterator != configuredSegments.end());
//     return *iterator;
// }

// void initializePipelineFixture(PipelineFixture& fixture, const uint32_t length)
// {
//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(fixture.paletteManager, fixture.outputFactory));
//     TEST_ASSERT_TRUE(fixture.renderingManager.begin());

//     auto bus = std::make_unique<FakePixelBus>(length);
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(fixture.pipeline, "main", std::move(bus)));
//     TEST_ASSERT_TRUE(
//         fixture.renderingManager.upsertSegment(makeConfiguredSegment("main", fixture.selectedPaletteSource)));
// }

// std::vector<lw::Color> renderedPixels(const RenderPipeline& pipeline)
// {
//     const lw::IPixelBus<lw::Color>* bus = lumalink::RenderPipelineTestAccess::findOutputBus(pipeline, "main");
//     TEST_ASSERT_NOT_NULL(bus);
//     const lw::PixelView<lw::Color>& pixels = bus->pixels();

//     std::vector<lw::Color> result(pixels.size());
//     for (std::size_t index = 0; index < pixels.size(); ++index)
//     {
//         result[index] = pixels[index];
//     }

//     return result;
// }

// bool loopAfterQueueDrain(RenderPipeline& pipeline)
// {
//     const bool firstLoopRendered = pipeline.loop();
//     return firstLoopRendered || pipeline.loop();
// }

} // namespace

// void test_palette_sampling_samples_static_palette_by_id()
// {
//     PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
//     initializePipelineFixture(fixture, 3);

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));

//     lumalink::RuntimePaletteHandle aurora = buildPaletteFromSource(makePaletteSourceForSelection("aurora"));
//     TEST_ASSERT_TRUE(static_cast<bool>(aurora));
//     std::vector<lw::Color> expected(3);
//     const size_t phaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(1U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, phaseIndex, expected));

//     const std::vector<lw::Color> actual = renderedPixels(fixture.pipeline);
//     TEST_ASSERT_TRUE(actual == expected);
// }

// void test_palette_sampling_missing_palette_id_uses_resolved_fallback()
// {
//     PipelineFixture fixture({});
//     initializePipelineFixture(fixture, 2);

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));

//     const std::string fallbackSource = lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF");
//     lumalink::RuntimePaletteHandle fallback = buildPaletteFromSource(fallbackSource);
//     TEST_ASSERT_TRUE(static_cast<bool>(fallback));
//     std::vector<lw::Color> expected(2);
//     const size_t phaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(1U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
//     options.wrapMode = lw::colors::palettes::WrapMode::Circular;
//     options.blendMode = lw::colors::palettes::BlendMode::Linear;
//     TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, phaseIndex, expected, options));

//     const std::vector<lw::Color> actual = renderedPixels(fixture.pipeline);
//     TEST_ASSERT_TRUE(actual == expected);
// }

// void test_palette_binding_rebinds_selected_palette_after_palette_edit()
// {
//     PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
//     initializePipelineFixture(fixture, 2);

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
//     const std::vector<lw::Color> before = renderedPixels(fixture.pipeline);

//     const std::string updatedSource = lumalink::makeFullRangeStopPaletteSource("FF0000", "00FF00");
//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(fixture.renderingManager, "main");
//     updatedSegment.paletteSource = updatedSource;
//     TEST_ASSERT_TRUE(fixture.renderingManager.upsertSegment(std::move(updatedSegment)));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
//     const std::vector<lw::Color> after = renderedPixels(fixture.pipeline);

//     TEST_ASSERT_FALSE(before == after);
// }

// void test_palette_binding_rebinds_removed_palette_to_fallback()
// {
//     PipelineFixture fixture(makePaletteSourceForSelection("aurora"));
//     initializePipelineFixture(fixture, 2);

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(fixture.renderingManager, "main");
//     updatedSegment.paletteSource.clear();
//     TEST_ASSERT_TRUE(fixture.renderingManager.upsertSegment(std::move(updatedSegment)));

//     const std::string fallbackSource = lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF");
//     lumalink::RuntimePaletteHandle fallback = buildPaletteFromSource(fallbackSource);
//     TEST_ASSERT_TRUE(static_cast<bool>(fallback));
//     std::vector<lw::Color> expected(2);
//     const size_t phaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(3U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     lw::colors::palettes::PaletteSampleOptions<lw::Color> options;
//     options.wrapMode = lw::colors::palettes::WrapMode::Circular;
//     options.blendMode = lw::colors::palettes::BlendMode::Linear;
//     TEST_ASSERT_EQUAL_UINT32(2, lw::colors::palettes::samplePalette(*fallback, phaseIndex, expected, options));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(fixture.pipeline));
//     const std::vector<lw::Color> actual = renderedPixels(fixture.pipeline);

//     TEST_ASSERT_TRUE(actual == expected);
// }

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_compute_tick_palette_phase_index_is_stable_for_zero_rate);
    // RUN_TEST(test_palette_sampling_samples_static_palette_by_id);
    // RUN_TEST(test_palette_sampling_missing_palette_id_uses_resolved_fallback);
    // RUN_TEST(test_palette_binding_rebinds_selected_palette_after_palette_edit);
    // RUN_TEST(test_palette_binding_rebinds_removed_palette_to_fallback);
    return UNITY_END();
}

int run_test_a4_palette_sampling()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}