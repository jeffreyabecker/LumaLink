#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <memory>
#include <sstream>
#include <vector>

#include "config/RenderingConfigs.h"
#include "render/PaletteDefinitions.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "modules/effects_core/firmware/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/IntensityInTimeOverlay.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/BaseEffect.h"
#include "platform/native/InMemoryRenderCommandQueue.h"
#include "render/FillEffect.h"
#include "render/OutputFactory.h"
#include "render/RenderPipeline.h"
#include "render/RenderStateTypes.h"
#include "render/WaveformEngine.h"
#include "test/support/include/OutputTestBuilders.h"
#include "TestPaletteFactories.h"
#include "RenderPipelineTestAccess.h"

using PicoLED::AddSegmentRenderCommand;
using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::EffectManager;
using PicoLED::EffectsCoreModule;
using PicoLED::InMemoryRenderCommandQueue;
using PicoLED::OutputDefinition;
using PicoLED::OutputFactory;
using PicoLED::OutputsConfig;
using PicoLED::OutputsModule;
using PicoLED::PaletteCatalogStore;
using PicoLED::PixelView;
using PicoLED::RenderCommandBatch;
using PicoLED::RenderCommandType;
using PicoLED::RenderingManager;
using PicoLED::RenderPipeline;
using PicoLED::RenderSegmentState;
using PicoLED::SegmentConfig;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRenderMode;
using PicoLED::SegmentRunConfig;
using PicoLED::ServiceRegistry;
using PicoLED::SetGlobalBrightnessRenderCommand;
using PicoLED::SetSegmentDisplayRenderCommand;
using PicoLED::SetSegmentEnabledRenderCommand;
using PicoLED::Render::BaseEffect;
using PicoLED::Test::HostFsFixture;
using PicoLED::Test::StripOutputOptions;

namespace
{

static constexpr std::string_view RandomCyclePaletteId = "lw.random-cycle";

static constexpr std::string_view FallbackPaletteId = "fallback";

std::string makeStaticPaletteStops()
{
    return PicoLED::makeFullRangeStopPaletteSource("000033", "00FFCC");
}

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

    void setBrightness(const BrightnessType brightness) override { brightness_ = brightness; }

    [[nodiscard]] BrightnessType brightness() const override { return brightness_; }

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
    BrightnessType brightness_ = std::numeric_limits<BrightnessType>::max();
    bool ready_ = true;
    uint32_t showCount_ = 0;
};

FakePixelBus* adoptFakeBus(RenderPipeline& pipeline, const char* key, std::unique_ptr<FakePixelBus> bus)
{
    FakePixelBus* busPtr = bus.get();
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, key, std::move(bus)));
    return busPtr;
}

FakePixelBus* adoptFakeBus(RenderPipeline& pipeline, const char* key, const uint32_t length)
{
    return adoptFakeBus(pipeline, key, std::make_unique<FakePixelBus>(length));
}

PicoLED::Color blendColor(const PicoLED::Color& foreground, const PicoLED::Color& background, const uint16_t progress)
{
    return lw::colors::palettes::TransitionSampler<PicoLED::Color,
                                                   lw::colors::palettes::ConstantSampler<PicoLED::Color>,
                                                   lw::colors::palettes::ConstantSampler<PicoLED::Color>,
                                                   lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
        lw::colors::palettes::ConstantSampler<PicoLED::Color>(foreground),
        lw::colors::palettes::ConstantSampler<PicoLED::Color>(background),
        lw::colors::palettes::ConstantSampler<uint16_t>(progress))(0);
}

PicoLED::Render::EffectRenderingContext makeTimingContext(const uint32_t positionUnits,
                                                          const uint32_t renderSequence = 0U,
                                                          const uint32_t tickQuantum = 1U,
                                                          const uint32_t tickDelta = 0U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return PicoLED::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
        .tickDelta = tickDelta,
    };
}

uint16_t computeSpaceOverlayLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
                                  const uint32_t positionUnits, const uint32_t phaseRate,
                                  const PicoLED::Render::WaveformEngine::Waveform waveform,
                                  const float phaseOffsetFraction = 0.0f, const float minimumLevel = 0.0f,
                                  const float maximumLevel = 1.0f)
{
    const uint16_t spatialPhase =
        pixelCount <= 1U ? 0U
                         : PicoLED::Render::EffectsHelper::scaleRatioToU16(static_cast<uint32_t>(pixelIndex),
                                                                           static_cast<uint32_t>(pixelCount));
    const uint16_t animatedPhase =
        phaseRate == 0U ? 0U
                        : PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(
                              makeTimingContext(positionUnits),
                              PicoLED::Render::EffectsHelper::rateFromWholeUnits(static_cast<int32_t>(phaseRate)));

    const PicoLED::Render::WaveformEngine::Settings settings{
        .cycleRate = PicoLED::Render::EffectsHelper::rateFromRawValue(65536),
        .waveform = waveform,
        .phaseOffsetFraction = static_cast<uint16_t>(
            0U - PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
        .phaseSkew = PicoLED::Render::WaveformEngine::SymmetricPhaseSkewValue,
        .minimumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
        .maximumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
    };

    return PicoLED::Render::WaveformEngine::computeLevelForPhase(
        static_cast<PicoLED::Render::WaveformEngine::waveform_value_t>(spatialPhase + animatedPhase), settings);
}

class CountingEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x43544E47u;

    explicit CountingEffect(const uint32_t scheduleHint = 10) : scheduleHint_(scheduleHint) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const PicoLED::Render::EffectRenderingContext&) const override
    {
        return scheduleHint_;
    }

    uint32_t renderCount = 0;
    uint32_t lastRenderSequence = 0;
    uint32_t lastTickIndex = 0;
    uint32_t lastTickDelta = 0;

  protected:
    void renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&,
                      const PicoLED::Render::EffectRenderingContext& timingContext) override
    {
        ++renderCount;
        lastRenderSequence = timingContext.renderSequence;
        lastTickIndex = timingContext.tickIndex;
        lastTickDelta = timingContext.tickDelta;

        if (pixels.size() != 0)
        {
            pixels[0] = PicoLED::Color{static_cast<uint16_t>(timingContext.renderSequence + 1U), 0, 0, 0, 0};
        }
    }

  private:
    uint32_t scheduleHint_ = 10;
};

class LifecycleTrackingEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x4C594645u;

    explicit LifecycleTrackingEffect(const uint32_t scheduleHint) : scheduleHint_(scheduleHint) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const PicoLED::Render::EffectRenderingContext&) const override
    {
        lastReturnedScheduleHintTicks = scheduleHint_;
        return scheduleHint_;
    }

    uint32_t beginCalls = 0;
    uint32_t renderCalls = 0;
    uint32_t lastRenderedRenderSequence = 0;
    uint32_t lastRenderedTickIndex = 0;
    uint32_t lastTickDelta = 0;
    uint32_t lastRenderedLength = 0;
    mutable uint32_t lastReturnedScheduleHintTicks = 0;

  protected:
    void onBegin(PixelView&, PicoLED::RuntimePaletteInterface&) override { ++beginCalls; }

    void renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&,
                      const PicoLED::Render::EffectRenderingContext& timingContext) override
    {
        ++renderCalls;
        lastRenderedRenderSequence = timingContext.renderSequence;
        lastRenderedTickIndex = timingContext.tickIndex;
        lastTickDelta = timingContext.tickDelta;
        lastRenderedLength = static_cast<uint32_t>(pixels.size());

        if (pixels.size() != 0)
        {
            pixels[0] = PicoLED::Color{static_cast<uint16_t>(timingContext.renderSequence + 1U), 0, 0, 0, 0};
        }
    }

  private:
    uint32_t scheduleHint_ = 1;
};

class SolidColorEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x534F4C44u;

    explicit SolidColorEffect(const PicoLED::Color color, const uint32_t scheduleHint = 16)
        : scheduleHint_(scheduleHint), color_(color)
    {
    }

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const PicoLED::Render::EffectRenderingContext&) const override
    {
        return scheduleHint_;
    }

  protected:
    void renderEffect(PixelView& pixels, PicoLED::RuntimePaletteInterface&,
                      const PicoLED::Render::EffectRenderingContext&) override
    {
        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            pixels[index] = color_;
        }
    }

  private:
    uint32_t scheduleHint_ = 16;
    PicoLED::Color color_{};
};

ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteId, std::string effectId = "")
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::move(key);
    if (!paletteId.empty())
    {
        if (paletteId == "cycle")
        {
            segment.paletteSource = std::string(RandomCyclePaletteId);
        }
        else
        {
            segment.paletteSource = paletteId == "aurora" ? makeStaticPaletteStops()
                                                          : PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF");
        }
    }
    if (!effectId.empty())
    {
        segment.effectStages.push_back(PicoLED::makeConfiguredRenderEffectStage(std::move(effectId)));
    }
    return segment;
}

PicoLED::ConfiguredRenderEffectStage makeEffectStage(std::string effectId,
                                                     std::vector<PicoLED::RenderEffectParameterDto> parameters = {})
{
    return PicoLED::makeConfiguredRenderEffectStage(std::move(effectId), std::move(parameters));
}

void addOutputs(RenderingManager& renderingManager, const OutputsConfig& outputsConfig)
{
    for (const OutputDefinition& outputConfig : outputsConfig.outputs)
    {
        TEST_ASSERT_TRUE(renderingManager.addOutput(outputConfig));
    }
}

void addSegmentDefinitions(RenderingManager& renderingManager, const SegmentConfig& segmentConfig)
{
    for (const SegmentDefinitionConfig& segment : segmentConfig.segments)
    {
        TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(segment));
    }
}

bool loopAfterQueueDrain(RenderPipeline& pipeline)
{
    const bool firstLoopRendered = pipeline.loop();
    return firstLoopRendered || pipeline.loop();
}

void writeFile(PicoLED::IFileSystem& filesystem, const std::string_view path, const std::string_view content)
{
    TEST_ASSERT_TRUE(filesystem.mkdir("/config"));
    PicoLED::FileHandle file = filesystem.open(path, PicoLED::FileOpenMode::Write);
    TEST_ASSERT_NOT_NULL(file.get());
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(content.size()), static_cast<uint32_t>(file->write(content)));
    file->close();
}

void writeDefaultCatalog(HostFsFixture& fixture)
{
    std::ostringstream content;
    content << R"({
    "version": 1,
    "palettes": [
        {
            "id": "fallback",
            "displayName": "Fallback",
            "sortOrder": 20.0,
            "source": {
                "stops": ")"
            << PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF") << R"("
            }
        },
        {
            "id": "aurora",
            "displayName": "Aurora",
            "sortOrder": 10.0,
            "source": {
                "stops": ")"
            << PicoLED::makeFullRangeStopPaletteSource("000033", "00FFCC") << R"("
            }
        }
    ]
})";

    writeFile(fixture.filesystem(), "/config/default-palettes.json", content.str());
}

void writeGeneratorCatalog(HostFsFixture& fixture)
{
    std::ostringstream content;
    content << R"({
    "version": 1,
    "palettes": [
        {
            "id": "fallback",
            "displayName": "Fallback",
            "sortOrder": 10.0,
            "source": {
                "stops": ")"
            << PicoLED::makeFullRangeStopPaletteSource("000000", "FFFFFF") << R"("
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
})";

    writeFile(fixture.filesystem(), "/config/default-palettes.json", content.str());
}

SegmentConfig makeSegmentTopologyConfig(const char* key, const char* outputKey, const uint32_t start,
                                        const uint32_t length)
{
    SegmentConfig segmentConfig;
    segmentConfig.segments.push_back(SegmentDefinitionConfig{
        .title = key,
        .key = key,
        .curated = true,
        .runs = {SegmentRunConfig{.outputKey = outputKey, .physicalStart = start, .physicalLength = length}},
    });
    return segmentConfig;
}

OutputsConfig makeOutputsConfig(const char* key, const uint32_t length)
{
    OutputsConfig outputsConfig;
    outputsConfig.outputs.push_back(PicoLED::Test::makeStripOutputDefinition({
        .key = key,
        .type = "debug-only",
        .length = length,
        .pin = 2,
    }));
    return outputsConfig;
}

OutputsConfig makeMappedOutputsConfig()
{
    OutputsConfig outputsConfig;

    outputsConfig.outputs.push_back(PicoLED::Test::makeStripOutputDefinition({
        .key = "main",
        .type = "debug-only",
        .length = 8,
        .pin = 2,
    }));
    outputsConfig.outputs.push_back(PicoLED::Test::makeStripOutputDefinition({
        .key = "accent",
        .type = "debug-only",
        .length = 4,
        .pin = 3,
    }));
    outputsConfig.outputs.push_back(PicoLED::Test::makeStripOutputDefinition({
        .key = "lamp",
        .type = "debug-only",
        .length = 1,
        .pin = 4,
    }));

    return outputsConfig;
}

SegmentConfig makeMappedSegmentConfig()
{
    SegmentConfig config;

    SegmentDefinitionConfig front;
    front.title = "Front Edge";
    front.key = "front";
    front.curated = true;
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 3,
    });
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 5,
        .physicalLength = 2,
    });
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "lamp",
        .physicalStart = 0,
        .physicalLength = 1,
    });

    SegmentDefinitionConfig accent;
    accent.title = "Accent Strip";
    accent.key = "accent-zone";
    accent.curated = true;
    accent.runs.push_back(SegmentRunConfig{
        .outputKey = "accent",
        .physicalStart = 1,
        .physicalLength = 3,
    });

    config.segments.push_back(std::move(front));
    config.segments.push_back(std::move(accent));
    return config;
}

SegmentConfig makeOverlappingMappedSegmentConfig()
{
    SegmentConfig config;

    SegmentDefinitionConfig overlap;
    overlap.title = "Overlap";
    overlap.key = "overlap";
    overlap.curated = true;
    overlap.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 3,
    });
    overlap.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 2,
        .physicalLength = 3,
    });

    config.segments.push_back(std::move(overlap));
    return config;
}

PicoLED::Render::EffectRegistration makeEffectRegistration(const char* effectId,
                                                           PicoLED::Render::EffectInstanceFactory factory)
{
    PicoLED::Render::EffectRegistration registration;
    registration.id = effectId;
    registration.displayName = effectId;
    registration.sourceModule = "test.render-pipeline";
    registration.description = effectId;
    registration.stageKind = PicoLED::Render::EffectStageKind::Source;
    registration.factory = std::move(factory);
    return registration;
}

std::string makeCatalogSource(std::string_view paletteId)
{
    return std::string(paletteId);
}

PicoLED::RuntimePaletteHandle buildResolvedPalette(const PaletteCatalogStore& paletteManager,
                                                   std::string_view paletteId)
{
    if (paletteId == "aurora")
    {
        return paletteManager.createPalette(makeStaticPaletteStops());
    }

    if (paletteId == "cycle")
    {
        return paletteManager.createPalette(RandomCyclePaletteId);
    }

    return paletteManager.createPalette(makeCatalogSource(paletteId));
}

} // namespace

void test_render_pipeline_renders_on_fixed_tick_schedule()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    const auto& runtimeSegmentsAfterFirstRender = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline);
    const auto runtimeSegmentAfterFirstRender = runtimeSegmentsAfterFirstRender.find("main");
    TEST_ASSERT_TRUE(runtimeSegmentAfterFirstRender != runtimeSegmentsAfterFirstRender.end());
    TEST_ASSERT_EQUAL_UINT32(11, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

    for (int i = 0; i < 9; ++i)
        TEST_ASSERT_FALSE(pipeline.loop());
    TEST_ASSERT_EQUAL_UINT32(11, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_EQUAL_UINT32(21, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

    for (int i = 0; i < 9; ++i)
        TEST_ASSERT_FALSE(pipeline.loop());
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_EQUAL_UINT32(3, countingEffectPtr->renderCount);
    TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->lastRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(3, busPtr->showCount());
}

void test_render_pipeline_renders_multiple_registered_segments_per_frame()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "main-solid", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{1000, 0, 0, 0, 0}, 10); })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "accent-solid", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{0, 2000, 0, 0, 0}, 20); })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* mainBusPtr = adoptFakeBus(pipeline, "main", 2);
    FakePixelBus* accentBusPtr = adoptFakeBus(pipeline, "accent", 2);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "main-solid")));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("accent", "aurora", "accent-solid")));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const PicoLED::Color mainColor{1000, 0, 0, 0, 0};
    const PicoLED::Color accentColor{0, 2000, 0, 0, 0};
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == mainColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[1] == accentColor);

    for (int i = 0; i < 9; ++i)
        (void)pipeline.loop();
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
    TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
}

void test_render_pipeline_keeps_rendering_when_output_is_busy()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto bus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* busPtr = bus.get();
    busPtr->setReady(false);
    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(10);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    busPtr = adoptFakeBus(pipeline, "main", std::move(bus));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    for (int i = 0; i < 9; ++i)
        (void)pipeline.loop();
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->renderCount);
    TEST_ASSERT_EQUAL_UINT32(0, busPtr->showCount());
}

void test_render_pipeline_skips_rendering_for_disabled_segments()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(1);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);

    ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "counting");
    configuredSegment.enabled = false;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_NOT_NULL(countingEffectPtr);
    TEST_ASSERT_EQUAL_UINT32(0, countingEffectPtr->renderCount);
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == PicoLED::Color{});
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == PicoLED::Color{});
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == PicoLED::Color{});
}

void test_render_pipeline_clears_pixels_when_segment_transitions_to_disabled()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "solid-red", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{2000, 0, 0, 0, 0}, 16); })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);
    const PicoLED::Color expectedColor{2000, 0, 0, 0, 0};

    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "solid-red")));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expectedColor);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expectedColor);

    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("main", false));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_TRUE(busPtr->pixels()[0] == PicoLED::Color{});
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == PicoLED::Color{});
}

void test_render_pipeline_renders_again_after_segment_transitions_to_enabled()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    CountingEffect* countingEffectPtr = nullptr;
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
                                                                         [&countingEffectPtr]()
                                                                         {
                                                                             auto effect =
                                                                                 std::make_unique<CountingEffect>(1);
                                                                             countingEffectPtr = effect.get();
                                                                             return effect;
                                                                         })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

    ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "counting");
    configuredSegment.enabled = false;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_NOT_NULL(countingEffectPtr);
    TEST_ASSERT_EQUAL_UINT32(0, countingEffectPtr->renderCount);
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == PicoLED::Color{});

    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("main", true));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_EQUAL_UINT32(1, countingEffectPtr->renderCount);
    const PicoLED::Color expectedFirstRender{1, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expectedFirstRender);
}

void test_render_pipeline_samples_selected_static_palette_through_default_effect()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, nullptr, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    std::array<PicoLED::Color, 3> expected{};
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    const size_t initialPhaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(1U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, initialPhaseIndex, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_refreshes_generator_backed_palette_between_frames()
{
    HostFsFixture fixture;
    writeGeneratorCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(
        makeEffectRegistration("default-10", []() { return std::make_unique<PicoLED::Render::FillEffect>(); })));
    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 4);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "cycle", "default-10")));

    std::vector<PicoLED::RenderEffectParameterDto> parameters;
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "scroll_rate", .value = int32_t{0}});
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "palette_step", .value = int32_t{8}});
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U, makeEffectStage("", parameters)));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    const std::array<PicoLED::Color, 4> firstFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                   busPtr->pixels()[3]};

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    const std::array<PicoLED::Color, 4> secondFrame{busPtr->pixels()[0], busPtr->pixels()[1], busPtr->pixels()[2],
                                                    busPtr->pixels()[3]};

    TEST_ASSERT_FALSE(firstFrame == secondFrame);
}

void test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "solid-red", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{65535, 0, 0, 0, 0}, 10); })));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "solid-red")));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const PicoLED::Color red{65535, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == red);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == red);

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U, makeEffectStage("")));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    std::vector<PicoLED::Color> expected(3);
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    const size_t phaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(3U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, phaseIndex, expected));

    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_accepts_filter_only_effect_stage_sequences()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    auto overlayHalf = makeEffectRegistration("overlay-half", []()
                                              { return std::make_unique<PicoLED::Render::IntensityInTimeOverlay>(); });
    overlayHalf.stageKind = PicoLED::Render::EffectStageKind::Filter;
    TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayHalf)));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U,
                                                            PicoLED::ConfiguredRenderEffectStage{
                                                                .requestedEffectId = "overlay-half",
                                                                .parameterValues = {},
                                                                .enabled = true,
                                                            }));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const auto runtimeSegmentIterator = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).find("main");
    TEST_ASSERT_TRUE(runtimeSegmentIterator != PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).end());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegmentIterator->second.effectStages.size()));
    TEST_ASSERT_NOT_NULL(runtimeSegmentIterator->second.effectStages[0].get());
    TEST_ASSERT_EQUAL_UINT32(1, busPtr->showCount());
}

void test_render_pipeline_delete_stage_mutation_shifts_remaining_stages()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "stage-0", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{1000, 0, 0, 0, 0}, 10); })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "stage-1", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{0, 1000, 0, 0, 0}, 10); })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "stage-2", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{0, 0, 1000, 0, 0}, 10); })));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "stage-3", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{1000, 1000, 0, 0, 0}, 10); })));

    InMemoryRenderCommandQueue queue;
    OutputFactory outputFactory;
    RenderPipeline pipeline(queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

    ConfiguredRenderSegmentState segment = makeConfiguredSegment("main", "aurora", "stage-0");
    segment.effectStages.push_back(makeEffectStage("stage-1"));
    segment.effectStages.push_back(makeEffectStage("stage-2"));
    segment.effectStages.push_back(makeEffectStage("stage-3"));

    TEST_ASSERT_TRUE(
        PicoLED::RenderPipelineTestAccess::applyCommand(pipeline, AddSegmentRenderCommand(segment, std::nullopt)));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::applyCommand(
        pipeline, PicoLED::DeleteSegmentEffectStageRenderCommand("main", 1U)));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::applyCommand(
        pipeline, PicoLED::DeleteSegmentEffectStageRenderCommand("main", 1U)));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::applyCommand(
        pipeline, PicoLED::DeleteSegmentEffectStageRenderCommand("main", 1U)));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const auto runtimeSegmentIterator = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).find("main");
    TEST_ASSERT_TRUE(runtimeSegmentIterator != PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).end());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegmentIterator->second.effectStages.size()));
    TEST_ASSERT_NOT_NULL(runtimeSegmentIterator->second.effectStages[0].get());
    const PicoLED::Color stage0Color{1000, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == stage0Color);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == stage0Color);
}

void test_render_pipeline_applies_global_brightness_to_existing_and_new_outputs()
{
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    InMemoryRenderCommandQueue queue;
    OutputFactory outputFactory;
    RenderPipeline pipeline(queue, outputFactory, &effectManager, &paletteManager);

    FakePixelBus* mainBus = adoptFakeBus(pipeline, "main", 2);
    TEST_ASSERT_EQUAL_UINT32(PicoLED::Color::MaxComponent, mainBus->brightness());

    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::applyCommand(
        pipeline, SetGlobalBrightnessRenderCommand(static_cast<PicoLED::Color::ComponentType>(77))));
    TEST_ASSERT_EQUAL_UINT32(77, mainBus->brightness());

    auto accentBus = std::make_unique<FakePixelBus>(1);
    FakePixelBus* accentBusPtr = accentBus.get();
    accentBus->setBrightness(12);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "accent", std::move(accentBus)));

    TEST_ASSERT_EQUAL_UINT32(12, accentBusPtr->brightness());
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::applyCommand(
        pipeline, SetGlobalBrightnessRenderCommand(static_cast<PicoLED::Color::ComponentType>(91))));
    TEST_ASSERT_EQUAL_UINT32(91, mainBus->brightness());
    TEST_ASSERT_EQUAL_UINT32(91, accentBusPtr->brightness());
}

void test_render_pipeline_switches_effect_instances_when_selection_changes()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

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

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    adoptFakeBus(pipeline, "main", 2);
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "count-a")));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_NOT_NULL(effectAPtr);
    TEST_ASSERT_EQUAL_UINT32(1, effectAPtr->renderCount);

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U, makeEffectStage("count-b")));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_NOT_NULL(effectBPtr);
    TEST_ASSERT_EQUAL_UINT32(1, effectBPtr->renderCount);
}

void test_render_pipeline_applies_overlay_after_base_effect()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "solid-red", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{2000, 0, 0, 0, 0}, 16); })));
    auto overlayHalf = makeEffectRegistration("overlay-half", []()
                                              { return std::make_unique<PicoLED::Render::IntensityInTimeOverlay>(); });
    overlayHalf.stageKind = PicoLED::Render::EffectStageKind::Filter;
    TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayHalf)));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

    ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "solid-red");
    configuredSegment.effectStages.push_back(PicoLED::ConfiguredRenderEffectStage{
        .requestedEffectId = "overlay-half",
        .parameterValues =
            {
                PicoLED::RenderEffectParameterDto{.id = "cycle_rate", .value = int32_t{0}},
                PicoLED::RenderEffectParameterDto{.id = "minimum_level", .value = 0.5f},
                PicoLED::RenderEffectParameterDto{.id = "maximum_level", .value = 0.5f},
                PicoLED::RenderEffectParameterDto{.id = "waveform", .value = std::string{"sine"}},
            },
        .enabled = true,
    });

    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const PicoLED::Color expected{1000, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected);
}

void test_render_pipeline_applies_overlay_phase_offset_fraction()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    EffectManager effectManager;
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
        "solid-red", []() { return std::make_unique<SolidColorEffect>(PicoLED::Color{2000, 0, 0, 0, 0}, 16); })));
    auto overlayShifted = makeEffectRegistration(
        "overlay-shifted", []() { return std::make_unique<PicoLED::Render::IntensityInSpaceOverlay>(); });
    overlayShifted.stageKind = PicoLED::Render::EffectStageKind::Filter;
    TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayShifted)));

    OutputFactory outputFactory;
    RenderPipeline pipeline(renderQueue.queue, outputFactory, &effectManager, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

    ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "solid-red");
    configuredSegment.effectStages.push_back(PicoLED::ConfiguredRenderEffectStage{
        .requestedEffectId = "overlay-shifted",
        .parameterValues =
            {
                PicoLED::RenderEffectParameterDto{.id = "drift_rate", .value = int32_t{0}},
                PicoLED::RenderEffectParameterDto{.id = "phase_offset_fraction", .value = 0.5f},
                PicoLED::RenderEffectParameterDto{.id = "minimum_level", .value = 0.0f},
                PicoLED::RenderEffectParameterDto{.id = "maximum_level", .value = 1.0f},
                PicoLED::RenderEffectParameterDto{.id = "waveform", .value = std::string{"triangle"}},
            },
        .enabled = true,
    });

    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const PicoLED::Color foreground{2000, 0, 0, 0, 0};
    const PicoLED::Color background{};
    const PicoLED::Color expected0 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(0U, 2U, 0U, 0U, PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    const PicoLED::Color expected1 =
        blendColor(foreground, background,
                   computeSpaceOverlayLevel(1U, 2U, 0U, 0U, PicoLED::Render::WaveformEngine::Waveform::Triangle, 0.5f));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected0);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected1);
}

void test_rendering_manager_publishes_related_segment_mutations_as_single_batch()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

    renderQueue.queue.clear();

    std::vector<PicoLED::RenderEffectParameterDto> parameters;
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "speed", .value = int32_t{42}});

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U, makeEffectStage("effects.custom", parameters)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
                            static_cast<uint8_t>(commands[0]->typeCode()));
    const auto* effectStageCommand = static_cast<const PicoLED::SetSegmentEffectStageRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_STRING("main", effectStageCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, effectStageCommand->stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.custom", effectStageCommand->effectStage.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectStageCommand->effectStage.parameterValues.size()));
    TEST_ASSERT_EQUAL_STRING("speed", effectStageCommand->effectStage.parameterValues[0].id.c_str());
    TEST_ASSERT_FALSE(renderQueue.queue.tryDequeue(commands));
}

void test_rendering_manager_publishes_segment_enabled_mutation_as_render_command()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

    renderQueue.queue.clear();

    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("main", false));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEnabled),
                            static_cast<uint8_t>(commands[0]->typeCode()));

    const auto* enabledCommand = static_cast<const SetSegmentEnabledRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_STRING("main", enabledCommand->segmentKey.c_str());
    TEST_ASSERT_FALSE(enabledCommand->enabled);
}

void test_rendering_manager_set_segment_effect_stages_preserves_stage_order()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "effects.original");
    configuredSegment.effectStages.push_back(makeEffectStage(
        "effects.overlay.original", {PicoLED::RenderEffectParameterDto{.id = "minimum_level", .value = 0.2f}}));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(configuredSegment)));

    renderQueue.queue.clear();

    std::vector<PicoLED::ConfiguredRenderEffectStage> replacementStages;
    replacementStages.push_back(makeEffectStage(
        "effects.replacement", {PicoLED::RenderEffectParameterDto{.id = "speed", .value = int32_t{7}}}));
    replacementStages.push_back(makeEffectStage(
        "effects.overlay.replacement", {PicoLED::RenderEffectParameterDto{.id = "minimum_level", .value = 0.6f}}));

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStages("main", replacementStages));
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(renderQueue.queue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
                            static_cast<uint8_t>(commands[0]->typeCode()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
                            static_cast<uint8_t>(commands[1]->typeCode()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
                            static_cast<uint8_t>(commands[2]->typeCode()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
                            static_cast<uint8_t>(commands[3]->typeCode()));

    const auto* sourceCommand = static_cast<const PicoLED::SetSegmentEffectStageRenderCommand*>(commands[2].get());
    const auto* overlayCommand = static_cast<const PicoLED::SetSegmentEffectStageRenderCommand*>(commands[3].get());
    TEST_ASSERT_EQUAL_STRING("main", sourceCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, sourceCommand->stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.replacement", sourceCommand->effectStage.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("speed", sourceCommand->effectStage.parameterValues[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("main", overlayCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, overlayCommand->stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.overlay.replacement", overlayCommand->effectStage.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("minimum_level", overlayCommand->effectStage.parameterValues[0].id.c_str());
}

void test_rendering_manager_publishes_overlay_mutations_as_segment_snapshots()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "effects.custom")));

    renderQueue.queue.clear();

    std::vector<PicoLED::RenderEffectParameterDto> parameters;
    parameters.push_back(PicoLED::RenderEffectParameterDto{.id = "minimum_level", .value = 0.25f});

    TEST_ASSERT_TRUE(
        renderingManager.setSegmentEffectStage("main", 1U, makeEffectStage("effects.overlay", parameters)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
                            static_cast<uint8_t>(commands[0]->typeCode()));

    const auto* effectStageCommand = static_cast<const PicoLED::SetSegmentEffectStageRenderCommand*>(commands[0].get());
    TEST_ASSERT_EQUAL_STRING("main", effectStageCommand->segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, effectStageCommand->stageIndex);
    TEST_ASSERT_EQUAL_STRING("effects.overlay", effectStageCommand->effectStage.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectStageCommand->effectStage.parameterValues.size()));
    TEST_ASSERT_EQUAL_STRING("minimum_level", effectStageCommand->effectStage.parameterValues[0].id.c_str());
}

void test_rendering_manager_emits_self_sufficient_runtime_mutation_commands()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig("main", 4));
    addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("front", "main", 1, 3));

    renderQueue.queue.clear();

    const ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("front", "aurora", "effects.demo");
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
    TEST_ASSERT_TRUE(renderQueue.queue.count() >= 1U);

    RenderCommandBatch commands;
    TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
    TEST_ASSERT_TRUE(static_cast<uint32_t>(commands.size()) >= 1U);

    const AddSegmentRenderCommand* addSegmentCommand = nullptr;
    const PicoLED::SetSegmentPaletteRenderCommand* paletteCommand = nullptr;
    std::vector<const PicoLED::SetSegmentEffectStageRenderCommand*> effectStageCommands;
    std::vector<const PicoLED::DeleteSegmentEffectStageRenderCommand*> deleteEffectStageCommands;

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

            case RenderCommandType::SetSegmentEffectStage:
                effectStageCommands.push_back(
                    static_cast<const PicoLED::SetSegmentEffectStageRenderCommand*>(command.get()));
                break;

            case RenderCommandType::DeleteSegmentEffectStage:
                deleteEffectStageCommands.push_back(
                    static_cast<const PicoLED::DeleteSegmentEffectStageRenderCommand*>(command.get()));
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
        TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(addSegmentCommand->configuredSegment.effectStages.size()));
        TEST_ASSERT_EQUAL_STRING("effects.demo",
                                 addSegmentCommand->configuredSegment.effectStages[0].requestedEffectId.c_str());
        TEST_ASSERT_TRUE(addSegmentCommand->segmentDefinition.has_value());
        TEST_ASSERT_EQUAL_STRING("front", addSegmentCommand->segmentDefinition->key.c_str());
    }
    else
    {
        TEST_ASSERT_NOT_NULL(paletteCommand);
        TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectStageCommands.size()));
        TEST_ASSERT_TRUE(deleteEffectStageCommands.empty());
        TEST_ASSERT_EQUAL_STRING("front", paletteCommand->segmentKey.c_str());
        TEST_ASSERT_TRUE(paletteCommand->paletteSource == configuredSegment.paletteSource);
        TEST_ASSERT_EQUAL_STRING("front", effectStageCommands[0]->segmentKey.c_str());
        TEST_ASSERT_EQUAL_UINT32(0, effectStageCommands[0]->stageIndex);
        TEST_ASSERT_EQUAL_STRING("effects.demo", effectStageCommands[0]->effectStage.requestedEffectId.c_str());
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

void test_render_pipeline_consumes_external_display_during_queue_drain()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig("main", 4));
    addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("front", "main", 0, 3));
    renderQueue.queue.clear();

    ConfiguredRenderSegmentState externalSegment = makeConfiguredSegment("front", "aurora", "");
    externalSegment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(externalSegment));

    RenderPipeline pipeline(renderQueue.queue, outputFactory, nullptr, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 4);

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{10, 20, 30, 0, 0},
        PicoLED::Color{40, 50, 60, 0, 0},
        PicoLED::Color{70, 80, 90, 0, 0},
    };

    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("front", colors));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_TRUE(busPtr->pixels()[0] == colors[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == colors[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == colors[2]);
    TEST_ASSERT_TRUE(busPtr->pixels()[3] == PicoLED::Color{});
    TEST_ASSERT_EQUAL_UINT32(1, busPtr->showCount());
}

void test_render_pipeline_renders_output_backed_segment_after_explicit_activation()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig("main", 3));
    renderQueue.queue.clear();

    RenderPipeline pipeline(renderQueue.queue, outputFactory, nullptr, &paletteManager);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
    addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("main", "main", 0, 3));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("main", makeConfiguredSegment("main", "aurora").paletteSource));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("main", true));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    std::array<PicoLED::Color, 3> expected{};
    PicoLED::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(aurora));
    const size_t activatedPhaseIndex = PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
        makeTimingContext(1U, 0U), PicoLED::Render::EffectsHelper::rateFromCycleDurationSeconds(
                                       PicoLED::Render::FillEffect::DefaultScrollDurationSeconds));
    TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, activatedPhaseIndex, expected));
    TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
    TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
    TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
}

void test_render_pipeline_tracks_curated_segment_definition_transitions_without_state_repair()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig("main", 4));
    renderQueue.queue.clear();

    RenderPipeline pipeline(renderQueue.queue, outputFactory);
    (void)adoptFakeBus(pipeline, "main", 4);

    SegmentDefinitionConfig definition;
    definition.title = "Front";
    definition.key = "front";
    definition.curated = false;
    definition.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 4,
    });

    TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
    TEST_ASSERT_FALSE(pipeline.loop());
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());

    definition.curated = true;
    TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const auto& curatedRuntimeSegments = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline);
    const auto curatedRuntimeSegment = curatedRuntimeSegments.find("front");
    TEST_ASSERT_TRUE(curatedRuntimeSegment != curatedRuntimeSegments.end());
    TEST_ASSERT_FALSE(curatedRuntimeSegment->second.enabled);
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(curatedRuntimeSegment->second.pixels.size()));

    definition.curated = false;
    TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());

    definition.curated = true;
    TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).size()));

    TEST_ASSERT_TRUE(renderingManager.removeSegmentDefinition("front"));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
}

void test_render_pipeline_clears_pixels_when_standalone_segment_is_removed()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    RenderPipeline pipeline(renderQueue.queue, outputFactory);
    FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 5);

    ConfiguredRenderSegmentState segment = makeConfiguredSegment("main", "");
    segment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{1, 2, 3, 0, 0},    PicoLED::Color{4, 5, 6, 0, 0},    PicoLED::Color{7, 8, 9, 0, 0},
        PicoLED::Color{10, 11, 12, 0, 0}, PicoLED::Color{13, 14, 15, 0, 0},
    };

    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("main", colors));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    for (std::size_t index = 0; index < colors.size(); ++index)
    {
        TEST_ASSERT_TRUE(busPtr->pixels()[index] == colors[index]);
    }

    TEST_ASSERT_TRUE(renderingManager.removeSegment("main"));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    for (std::size_t index = 0; index < colors.size(); ++index)
    {
        TEST_ASSERT_TRUE(busPtr->pixels()[index] == PicoLED::Color{});
    }

    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
    TEST_ASSERT_EQUAL_UINT32(2, busPtr->showCount());
}

void test_render_pipeline_clears_pixels_when_mapped_segment_definition_is_removed()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeMappedOutputsConfig());
    addSegmentDefinitions(renderingManager, makeMappedSegmentConfig());
    renderQueue.queue.clear();

    auto mainBus = std::make_unique<FakePixelBus>(8);
    FakePixelBus* mainBusPtr = mainBus.get();
    auto lampBus = std::make_unique<FakePixelBus>(1);
    FakePixelBus* lampBusPtr = lampBus.get();

    RenderPipeline pipeline(renderQueue.queue, outputFactory);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "lamp", std::move(lampBus)));

    ConfiguredRenderSegmentState segment = makeConfiguredSegment("front", "");
    segment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{1, 2, 3, 0, 0},    PicoLED::Color{4, 5, 6, 0, 0},    PicoLED::Color{7, 8, 9, 0, 0},
        PicoLED::Color{10, 11, 12, 0, 0}, PicoLED::Color{13, 14, 15, 0, 0}, PicoLED::Color{16, 17, 18, 0, 0},
    };

    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("front", colors));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == colors[0]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == colors[1]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[2] == colors[2]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[3] == PicoLED::Color{});
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[4] == PicoLED::Color{});
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[5] == colors[3]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[6] == colors[4]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[7] == PicoLED::Color{});
    TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == colors[5]);

    TEST_ASSERT_TRUE(renderingManager.removeSegmentDefinition("front"));
    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    for (const uint32_t index : {0U, 1U, 2U, 5U, 6U, 7U})
    {
        TEST_ASSERT_TRUE(mainBusPtr->pixels()[index] == PicoLED::Color{});
    }

    TEST_ASSERT_TRUE(mainBusPtr->pixels()[3] == PicoLED::Color{});
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[4] == PicoLED::Color{});
    TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == PicoLED::Color{});
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
    TEST_ASSERT_EQUAL_UINT32(2, mainBusPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(2, lampBusPtr->showCount());
}

void test_render_pipeline_concatenates_segment_runs_into_external_surface()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeMappedOutputsConfig());
    addSegmentDefinitions(renderingManager, makeMappedSegmentConfig());
    renderQueue.queue.clear();

    auto mainBus = std::make_unique<FakePixelBus>(8);
    FakePixelBus* mainBusPtr = mainBus.get();
    auto lampBus = std::make_unique<FakePixelBus>(1);
    FakePixelBus* lampBusPtr = lampBus.get();

    RenderPipeline pipeline(renderQueue.queue, outputFactory);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "lamp", std::move(lampBus)));

    ConfiguredRenderSegmentState segment = makeConfiguredSegment("front", "");
    segment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

    const std::vector<PicoLED::Color> colors{
        PicoLED::Color{1, 2, 3, 4, 5},      PicoLED::Color{6, 7, 8, 9, 10},     PicoLED::Color{11, 12, 13, 14, 15},
        PicoLED::Color{16, 17, 18, 19, 20}, PicoLED::Color{21, 22, 23, 24, 25}, PicoLED::Color{26, 27, 28, 29, 30},
    };
    TEST_ASSERT_TRUE(renderingManager.setSegmentDisplay("front", colors));

    TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

    const auto& runtimeSegments = PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegments.size()));
    const auto runtimeSegment = runtimeSegments.find("front");
    TEST_ASSERT_TRUE(runtimeSegment != runtimeSegments.end());
    TEST_ASSERT_EQUAL_UINT32(6, static_cast<uint32_t>(runtimeSegment->second.pixels.size()));
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(runtimeSegment->second.outputKeys.size()));
    TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[0] == "main");
    TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[1] == "main");
    TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[2] == "lamp");

    TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == colors[0]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == colors[1]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[2] == colors[2]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[5] == colors[3]);
    TEST_ASSERT_TRUE(mainBusPtr->pixels()[6] == colors[4]);
    TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == colors[5]);
}

void test_render_pipeline_rejects_overlapping_segment_runs()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    RenderingManager renderingManager(configurationManager);
    RenderQueueFixture renderQueue(renderingManager);
    OutputFactory outputFactory;
    ServiceRegistry services;
    OutputsModule outputsModule;

    TEST_ASSERT_TRUE(configurationManager.begin());
    services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
    TEST_ASSERT_TRUE(outputsModule.initialize(services));
    renderingManager.bindOutputFactory(outputFactory);
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig("main", 8));
    addSegmentDefinitions(renderingManager, makeOverlappingMappedSegmentConfig());
    renderQueue.queue.clear();

    auto mainBus = std::make_unique<FakePixelBus>(8);

    RenderPipeline pipeline(renderQueue.queue, outputFactory);
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));

    ConfiguredRenderSegmentState segment = makeConfiguredSegment("overlap", "");
    segment.renderMode = PicoLED::SegmentRenderMode::External;
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

    TEST_ASSERT_FALSE(pipeline.loop());
    TEST_ASSERT_TRUE(PicoLED::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
}

void test_base_effect_keeps_timing_separate_from_runtime_state()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    std::array<PicoLED::Color, 2> firstPixels{};
    std::array<lw::PixelView<PicoLED::Color>::ChunkType, 1> firstChunks{{{firstPixels.data(), firstPixels.size()}}};
    lw::PixelView<PicoLED::Color> firstView(
        std::span<lw::PixelView<PicoLED::Color>::ChunkType>(firstChunks.data(), firstChunks.size()));
    PicoLED::RuntimePaletteHandle palette = buildResolvedPalette(paletteManager, "aurora");
    TEST_ASSERT_TRUE(static_cast<bool>(palette));

    LifecycleTrackingEffect effect(10);

    effect.render(firstView, *palette, makeTimingContext(0U, 0U));
    const uint32_t firstScheduleHintTicks = effect.computeScheduleHint(makeTimingContext(0U, 0U));

    TEST_ASSERT_EQUAL_UINT32(10, firstScheduleHintTicks);
    TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(1, effect.renderCalls);
    TEST_ASSERT_EQUAL_UINT32(0, effect.lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(0, effect.lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(0, effect.lastTickDelta);
    TEST_ASSERT_EQUAL_UINT32(2, effect.lastRenderedLength);
    TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedScheduleHintTicks);

    std::array<PicoLED::Color, 5> secondPixels{};
    std::array<lw::PixelView<PicoLED::Color>::ChunkType, 1> secondChunks{{{secondPixels.data(), secondPixels.size()}}};
    lw::PixelView<PicoLED::Color> secondView(
        std::span<lw::PixelView<PicoLED::Color>::ChunkType>(secondChunks.data(), secondChunks.size()));

    effect.render(secondView, *palette, makeTimingContext(1U, 1U));
    const uint32_t secondScheduleHintTicks = effect.computeScheduleHint(makeTimingContext(1U, 1U));

    TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(2, effect.renderCalls);
    TEST_ASSERT_EQUAL_UINT32(1, effect.lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(1, effect.lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(0, effect.lastTickDelta);
    TEST_ASSERT_EQUAL_UINT32(5, effect.lastRenderedLength);
    TEST_ASSERT_EQUAL_UINT32(10, secondScheduleHintTicks);
    TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedScheduleHintTicks);
}

void test_effects_helper_relative_timing_matches_across_equal_tick_positions()
{
    const PicoLED::Render::EffectRenderingContext fineTickContext = makeTimingContext(250U, 250U, 1U);
    const PicoLED::Render::EffectRenderingContext coarseTickContext = makeTimingContext(1250U, 50U, 5U);
    const auto cycleRate = PicoLED::Render::EffectsHelper::rateFromWholeUnits(1000);
    const auto scrollRate = PicoLED::Render::EffectsHelper::rateFromWholeUnits(256);

    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(fineTickContext, cycleRate),
                             PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(coarseTickContext, cycleRate));
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
                                 fineTickContext, scrollRate, 0.25f)),
                             static_cast<uint32_t>(PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(
                                 coarseTickContext, scrollRate, 0.25f)));
    TEST_ASSERT_EQUAL_UINT16(
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(fineTickContext, cycleRate, false).seamPosition,
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(coarseTickContext, cycleRate, false).seamPosition);
    TEST_ASSERT_EQUAL_UINT16(
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(fineTickContext, cycleRate, true).seamPosition,
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(coarseTickContext, cycleRate, true).seamPosition);
}

void test_effects_helper_tick_increment_model_consistent_across_rate_scale_pairs()
{
    const PicoLED::Render::EffectRenderingContext fastRateTiming = makeTimingContext(64U, 64U);
    const PicoLED::Render::EffectRenderingContext slowRateTiming = makeTimingContext(128U, 128U);
    const auto fastRate = PicoLED::Render::EffectsHelper::rateFromWholeUnits(256);
    const auto slowRate = PicoLED::Render::EffectsHelper::rateFromWholeUnits(128);

    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(fastRateTiming, fastRate),
                             PicoLED::Render::EffectsHelper::computeTickCyclePhaseU16(slowRateTiming, slowRate));
    TEST_ASSERT_EQUAL_UINT32(
        static_cast<uint32_t>(PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(fastRateTiming, fastRate)),
        static_cast<uint32_t>(PicoLED::Render::EffectsHelper::computeTickPalettePhaseIndex(slowRateTiming, slowRate)));
    TEST_ASSERT_EQUAL_UINT16(
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(fastRateTiming, fastRate, false).seamPosition,
        PicoLED::Render::EffectsHelper::computeTickTravelBlendState(slowRateTiming, slowRate, false).seamPosition);
}

void test_render_pipeline_pipeline_tick_index_increments_per_call()
{
    // pipelineTickIndex_ is incremented before the empty-outputs guard, so
    // an otherwise empty pipeline is sufficient to verify increment behavior.
    InMemoryRenderCommandQueue queue;
    OutputFactory outputFactory;
    RenderPipeline pipeline(queue, outputFactory);

    for (uint32_t i = 0; i < 100; ++i)
        (void)pipeline.loop();
    TEST_ASSERT_EQUAL_UINT32(100U, PicoLED::RenderPipelineTestAccess::pipelineTickIndex(pipeline));

    for (uint32_t i = 0; i < 400; ++i)
        (void)pipeline.loop();
    TEST_ASSERT_EQUAL_UINT32(500U, PicoLED::RenderPipelineTestAccess::pipelineTickIndex(pipeline));
}

void test_render_segment_state_mode_behaviors_preserved_under_tick_scheduling()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    // Off mode: pixels cleared on first call, nextEligibleFrameIndex stays 0
    {
        std::vector<PicoLED::Color> storage(3, PicoLED::Color{500, 0, 0, 0, 0});
        std::array<PicoLED::PixelView::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

        RenderSegmentState segment;
        segment.segmentKey = "test";
        segment.renderMode = SegmentRenderMode::Off;
        segment.pixels = PicoLED::PixelView(std::span<PicoLED::PixelView::ChunkType>(chunks.data(), 1));

        const auto result = segment.renderDueFrame(50);
        TEST_ASSERT_FALSE(result.rendered);
        TEST_ASSERT_TRUE(result.outputShowNeeded);
        TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
        TEST_ASSERT_TRUE(segment.offPixelsCleared);
        TEST_ASSERT_TRUE(storage[0] == PicoLED::Color{});

        // Second call: already cleared, no work done
        const auto result2 = segment.renderDueFrame(60);
        TEST_ASSERT_FALSE(result2.rendered);
        TEST_ASSERT_FALSE(result2.outputShowNeeded);
        TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
    }

    // Missing palette: nextEligibleFrameIndex = tickIndex + 1 (one tick retry)
    {
        std::vector<PicoLED::Color> storage(3);
        std::array<PicoLED::PixelView::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

        RenderSegmentState segment;
        segment.segmentKey = "test";
        segment.renderMode = SegmentRenderMode::Effect;
        segment.effectStages.push_back(std::make_unique<CountingEffect>(10));
        segment.pixels = PicoLED::PixelView(std::span<PicoLED::PixelView::ChunkType>(chunks.data(), 1));
        // palette intentionally empty

        const auto result = segment.renderDueFrame(70);
        TEST_ASSERT_FALSE(result.rendered);
        TEST_ASSERT_EQUAL_UINT32(71, segment.nextEligibleFrameIndex);
    }

    // External mode: no render, nextEligibleFrameIndex stays 0
    {
        std::vector<PicoLED::Color> storage(3);
        std::array<PicoLED::PixelView::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

        RenderSegmentState segment;
        segment.segmentKey = "test";
        segment.renderMode = SegmentRenderMode::External;
        segment.pixels = PicoLED::PixelView(std::span<PicoLED::PixelView::ChunkType>(chunks.data(), 1));

        const auto result = segment.renderDueFrame(80);
        TEST_ASSERT_FALSE(result.rendered);
        TEST_ASSERT_FALSE(result.outputShowNeeded);
        TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
    }
}

void test_render_segment_state_multi_stage_uses_single_shared_timing_context()
{
    HostFsFixture fixture;
    writeDefaultCatalog(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PaletteCatalogStore paletteManager;
    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(paletteManager.begin());

    std::vector<PicoLED::Color> storage(2);
    std::array<PicoLED::PixelView::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

    auto stageAEffect = std::make_unique<LifecycleTrackingEffect>(1U);
    auto stageBEffect = std::make_unique<LifecycleTrackingEffect>(4U);
    LifecycleTrackingEffect* stageAPtr = stageAEffect.get();
    LifecycleTrackingEffect* stageBPtr = stageBEffect.get();

    RenderSegmentState segment;
    segment.segmentKey = "test";
    segment.renderMode = SegmentRenderMode::Effect;
    segment.palette = buildResolvedPalette(paletteManager, "fallback");
    segment.effectStages.push_back(std::move(stageAEffect));
    segment.effectStages.push_back(std::move(stageBEffect));
    segment.pixels = PicoLED::PixelView(std::span<PicoLED::PixelView::ChunkType>(chunks.data(), 1));

    // Both stages receive the same render sequence, tick index, and tick delta.
    const auto result = segment.renderDueFrame(0);
    TEST_ASSERT_TRUE(result.rendered);
    TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastTickDelta);
    TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastTickDelta);

    // Minimum schedule hint wins: the earliest stage requests the next tick.
    TEST_ASSERT_EQUAL_UINT32(1U, segment.nextEligibleFrameIndex);

    // Second render one tick later: both stages still share the same timing basis.
    const auto result2 = segment.renderDueFrame(1);
    TEST_ASSERT_TRUE(result2.rendered);
    TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastRenderedRenderSequence);
    TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastRenderedTickIndex);
    TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastTickDelta);
    TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastTickDelta);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_render_pipeline_renders_on_fixed_tick_schedule);
    RUN_TEST(test_render_pipeline_renders_multiple_registered_segments_per_frame);
    RUN_TEST(test_render_pipeline_keeps_rendering_when_output_is_busy);
    RUN_TEST(test_render_pipeline_skips_rendering_for_disabled_segments);
    RUN_TEST(test_render_pipeline_clears_pixels_when_segment_transitions_to_disabled);
    RUN_TEST(test_render_pipeline_renders_again_after_segment_transitions_to_enabled);
    RUN_TEST(test_render_pipeline_samples_selected_static_palette_through_default_effect);
    RUN_TEST(test_render_pipeline_refreshes_generator_backed_palette_between_frames);
    RUN_TEST(test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset);
    RUN_TEST(test_render_pipeline_accepts_filter_only_effect_stage_sequences);
    RUN_TEST(test_render_pipeline_switches_effect_instances_when_selection_changes);
    RUN_TEST(test_render_pipeline_applies_overlay_after_base_effect);
    RUN_TEST(test_render_pipeline_applies_overlay_phase_offset_fraction);
    RUN_TEST(test_rendering_manager_publishes_related_segment_mutations_as_single_batch);
    RUN_TEST(test_rendering_manager_publishes_segment_enabled_mutation_as_render_command);
    RUN_TEST(test_rendering_manager_set_segment_effect_stages_preserves_stage_order);
    RUN_TEST(test_rendering_manager_publishes_overlay_mutations_as_segment_snapshots);
    RUN_TEST(test_rendering_manager_emits_self_sufficient_runtime_mutation_commands);
    RUN_TEST(test_render_pipeline_consumes_external_display_during_queue_drain);
    RUN_TEST(test_render_pipeline_renders_output_backed_segment_after_explicit_activation);
    RUN_TEST(test_render_pipeline_tracks_curated_segment_definition_transitions_without_state_repair);
    RUN_TEST(test_render_pipeline_clears_pixels_when_standalone_segment_is_removed);
    RUN_TEST(test_render_pipeline_clears_pixels_when_mapped_segment_definition_is_removed);
    RUN_TEST(test_render_pipeline_concatenates_segment_runs_into_external_surface);
    RUN_TEST(test_render_pipeline_rejects_overlapping_segment_runs);
    RUN_TEST(test_render_pipeline_delete_stage_mutation_shifts_remaining_stages);
    RUN_TEST(test_render_pipeline_applies_global_brightness_to_existing_and_new_outputs);
    RUN_TEST(test_base_effect_keeps_timing_separate_from_runtime_state);
    RUN_TEST(test_effects_helper_relative_timing_matches_across_equal_tick_positions);
    RUN_TEST(test_effects_helper_tick_increment_model_consistent_across_rate_scale_pairs);
    RUN_TEST(test_render_pipeline_pipeline_tick_index_increments_per_call);
    RUN_TEST(test_render_segment_state_mode_behaviors_preserved_under_tick_scheduling);
    RUN_TEST(test_render_segment_state_multi_stage_uses_single_shared_timing_context);
    return UNITY_END();
}

int run_test_a4_render_pipeline()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
