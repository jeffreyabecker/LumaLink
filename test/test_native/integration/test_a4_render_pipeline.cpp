#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <memory>
#include <sstream>
#include <variant>
#include <vector>

#include "RenderingConfigs.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "HostFsFixture.h"
#include "ConfigurationManager.h"
#include "modules/effects_core/firmware/EffectManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "modules/effects_core/firmware/effects/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInTimeOverlay.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/BaseEffect.h"
#include "render/ConfiguredRenderSegmentStateDiff.h"
#include "NativeThreadSafeQueue.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/effects/TravelBlendState.h"
#include "render/OutputFactory.h"
#include "render/RenderPipeline.h"
#include "render/RenderStateTypes.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"
#include "BuiltInPaletteModuleSupport.h"
#include "test/support/include/OutputTestBuilders.h"
#include "TestPaletteFactories.h"
#include "RenderPipelineTestAccess.h"

using lumalink::AddSegmentRenderCommand;
using lumalink::ConfigurationManager;
using lumalink::ConfiguredRenderSegmentState;
using lumalink::ConfiguredRenderSegmentStateDiff;
using lumalink::EffectManager;
using lumalink::EffectsCoreModule;
using lumalink::NativeThreadSafeQueue;
using lumalink::OutputDefinition;
using lumalink::OutputFactory;
using lumalink::OutputsConfig;
using lumalink::OutputsModule;
using lumalink::PaletteCatalogStore;
using lumalink::RenderCommandBatch;
using lumalink::RenderCommandType;
using lumalink::RenderingManager;
using lumalink::RenderPipeline;
using lumalink::RenderSegmentState;
using lumalink::SegmentConfig;
using lumalink::SegmentDefinitionConfig;
using lumalink::SegmentRenderMode;
using lumalink::SegmentRunConfig;
using lumalink::ServiceRegistry;
using lumalink::DeleteSegmentRenderCommand;
using lumalink::SetGlobalBrightnessRenderCommand;
using lumalink::SetSegmentDisplayRenderCommand;
using lumalink::SetSegmentEnabledRenderCommand;
using lumalink::SetSegmentRenderModeRenderCommand;
using lumalink::render::BaseEffect;
using lumalink::test::HostFsFixture;
using lumalink::test::StripOutputOptions;

namespace
{

// static constexpr std::string_view RandomCyclePaletteId = "lw.random-cycle";

// static constexpr std::string_view FallbackPaletteId = "fallback";

// std::string makeStaticPaletteStops()
// {
//     return lumalink::makeFullRangeStopPaletteSource("000033", "00FFCC");
// }

// struct RenderQueueFixture
// {
//     explicit RenderQueueFixture(RenderingManager& renderingManager) { renderingManager.bindRenderCommandQueue(queue); }

//     NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue{};
// };

// class FakePixelBus : public lw::IPixelBus<lw::Color>
// {
//   public:
//     explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

//     void begin() override {}

//     void show() override { ++showCount_; }

//      bool isReadyToUpdate() const override { return ready_; }

//     void setBrightness(const BrightnessType brightness) override { brightness_ = brightness; }

//      BrightnessType brightness() const override { return brightness_; }

//     lw::PixelView<lw::Color>& pixels() override { return view_; }

//     const lw::PixelView<lw::Color>& pixels() const override { return view_; }

//     void setReady(const bool ready) { ready_ = ready; }

//      uint32_t showCount() const { return showCount_; }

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
//     bool ready_ = true;
//     uint32_t showCount_ = 0;
// };

// FakePixelBus* adoptFakeBus(RenderPipeline& pipeline, const char* key, std::unique_ptr<FakePixelBus> bus)
// {
//     FakePixelBus* busPtr = bus.get();
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, key, std::move(bus)));
//     return busPtr;
// }

// FakePixelBus* adoptFakeBus(RenderPipeline& pipeline, const char* key, const uint32_t length)
// {
//     return adoptFakeBus(pipeline, key, std::make_unique<FakePixelBus>(length));
// }

// lw::Color blendColor(const lw::Color& foreground, const lw::Color& background, const uint16_t progress)
// {
//     return lw::colors::palettes::TransitionSampler<lw::Color, lw::colors::palettes::ConstantSampler<lw::Color>,
//                                                    lw::colors::palettes::ConstantSampler<lw::Color>,
//                                                    lw::colors::palettes::ConstantSampler<uint16_t>, uint16_t>(
//         lw::colors::palettes::ConstantSampler<lw::Color>(foreground),
//         lw::colors::palettes::ConstantSampler<lw::Color>(background),
//         lw::colors::palettes::ConstantSampler<uint16_t>(progress))(0);
// }

// lumalink::render::EffectRenderingContext makeTimingContext(const uint32_t positionUnits,
//                                                           const uint32_t renderSequence = 0U,
//                                                           const uint32_t tickQuantum = 1U,
//                                                           const uint32_t tickDelta = 0U)
// {
//     const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
//     return lumalink::render::EffectRenderingContext{
//         .renderSequence = renderSequence,
//         .tickIndex = positionUnits / quantum,
//         .tickDelta = tickDelta,
//     };
// }

// uint16_t computeSpaceOverlayLevel(const std::size_t pixelIndex, const std::size_t pixelCount,
//                                   const uint32_t positionUnits, const uint32_t phaseRate,
//                                   const lumalink::effects::waveform_engine::Waveform waveform,
//                                   const float phaseOffsetFraction = 0.0f, const float minimumLevel = 0.0f,
//                                   const float maximumLevel = 1.0f)
// {
//     const uint16_t spatialPhase =
//         pixelCount <= 1U ? 0U
//                          : lumalink::effects::scaleRatioToU16(static_cast<uint32_t>(pixelIndex),
//                                                                            static_cast<uint32_t>(pixelCount));
//     const uint16_t animatedPhase =
//         phaseRate == 0U ? 0U
//                         : lumalink::effects::computeTickCyclePhaseU16(
//                               makeTimingContext(positionUnits),
//                             lumalink::effects::rateFromWholeUnits(static_cast<int32_t>(phaseRate)));

//     const lumalink::effects::waveform_engine::Settings settings{
//         .cycleRate = lumalink::effects::rendering_rate_t::fromRaw(65536),
//         .waveform = waveform,
//         .phaseOffsetFraction = static_cast<uint16_t>(
//             0U - lumalink::effects::sanitizeUnitIntervalU16(std::clamp(phaseOffsetFraction, 0.0f, 1.0f))),
//         .phaseSkew = lumalink::effects::waveform_engine::SymmetricPhaseSkewValue,
//         .minimumLevel = lumalink::effects::sanitizeUnitIntervalU16(std::clamp(minimumLevel, 0.0f, 1.0f)),
//         .maximumLevel = lumalink::effects::sanitizeUnitIntervalU16(std::clamp(maximumLevel, 0.0f, 1.0f)),
//     };

//     return lumalink::effects::waveform_engine::computeLevelForPhase(
//         static_cast<lumalink::effects::waveform_engine::waveform_value_t>(spatialPhase + animatedPhase), settings);
// }

// class CountingEffect : public BaseEffect
// {
//   public:
//     static constexpr uint32_t SyncTypeCode = 0x43544E47u;

//     explicit CountingEffect(const uint32_t scheduleHint = 10) : scheduleHint_(scheduleHint) {}

//      uint32_t typeCode() const override { return SyncTypeCode; }

//      uint32_t computeScheduleHint(const lumalink::render::EffectRenderingContext&) const override
//     {
//         return scheduleHint_;
//     }

//     uint32_t renderCount = 0;
//     uint32_t lastRenderSequence = 0;
//     uint32_t lastTickIndex = 0;
//     uint32_t lastTickDelta = 0;

//   protected:
//     void renderEffect(lw::PixelView<lw::Color>& pixels, lumalink::RuntimePaletteInterface&,
//                       const lumalink::render::EffectRenderingContext& timingContext) override
//     {
//         ++renderCount;
//         lastRenderSequence = timingContext.renderSequence;
//         lastTickIndex = timingContext.tickIndex;
//         lastTickDelta = timingContext.tickDelta;

//         if (pixels.size() != 0)
//         {
//             pixels[0] = lw::Color{static_cast<uint16_t>(timingContext.renderSequence + 1U), 0, 0, 0, 0};
//         }
//     }

//   private:
//     uint32_t scheduleHint_ = 10;
// };

// class LifecycleTrackingEffect : public BaseEffect
// {
//   public:
//     static constexpr uint32_t SyncTypeCode = 0x4C594645u;

//     explicit LifecycleTrackingEffect(const uint32_t scheduleHint) : scheduleHint_(scheduleHint) {}

//      uint32_t typeCode() const override { return SyncTypeCode; }

//      uint32_t computeScheduleHint(const lumalink::render::EffectRenderingContext&) const override
//     {
//         lastReturnedScheduleHintTicks = scheduleHint_;
//         return scheduleHint_;
//     }

//     uint32_t beginCalls = 0;
//     uint32_t renderCalls = 0;
//     uint32_t lastRenderedRenderSequence = 0;
//     uint32_t lastRenderedTickIndex = 0;
//     uint32_t lastTickDelta = 0;
//     uint32_t lastRenderedLength = 0;
//     mutable uint32_t lastReturnedScheduleHintTicks = 0;

//   protected:
//     void onBegin(lw::PixelView<lw::Color>&, lumalink::RuntimePaletteInterface&) override { ++beginCalls; }

//     void renderEffect(lw::PixelView<lw::Color>& pixels, lumalink::RuntimePaletteInterface&,
//                       const lumalink::render::EffectRenderingContext& timingContext) override
//     {
//         ++renderCalls;
//         lastRenderedRenderSequence = timingContext.renderSequence;
//         lastRenderedTickIndex = timingContext.tickIndex;
//         lastTickDelta = timingContext.tickDelta;
//         lastRenderedLength = static_cast<uint32_t>(pixels.size());

//         if (pixels.size() != 0)
//         {
//             pixels[0] = lw::Color{static_cast<uint16_t>(timingContext.renderSequence + 1U), 0, 0, 0, 0};
//         }
//     }

//   private:
//     uint32_t scheduleHint_ = 1;
// };

// class SolidColorEffect : public BaseEffect
// {
//   public:
//     static constexpr uint32_t SyncTypeCode = 0x534F4C44u;

//     explicit SolidColorEffect(const lw::Color color, const uint32_t scheduleHint = 16)
//         : scheduleHint_(scheduleHint), color_(color)
//     {
//     }

//      uint32_t typeCode() const override { return SyncTypeCode; }

//      uint32_t computeScheduleHint(const lumalink::render::EffectRenderingContext&) const override
//     {
//         return scheduleHint_;
//     }

//   protected:
//     void renderEffect(lw::PixelView<lw::Color>& pixels, lumalink::RuntimePaletteInterface&,
//                       const lumalink::render::EffectRenderingContext&) override
//     {
//         for (std::size_t index = 0; index < pixels.size(); ++index)
//         {
//             pixels[index] = color_;
//         }
//     }

//   private:
//     uint32_t scheduleHint_ = 16;
//     lw::Color color_{};
// };

// ConfiguredRenderSegmentState makeConfiguredSegment(std::string key, std::string paletteId, std::string effectId = "")
// {
//     ConfiguredRenderSegmentState segment;
//     segment.segmentKey = std::move(key);
//     if (!paletteId.empty())
//     {
//         if (paletteId == "cycle")
//         {
//             segment.paletteSource = std::string(RandomCyclePaletteId);
//         }
//         else
//         {
//             segment.paletteSource = paletteId == "aurora" ? makeStaticPaletteStops()
//                                                           : lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF");
//         }
//     }
//     if (!effectId.empty())
//     {
//         segment.effectStages.push_back(lumalink::makeConfiguredRenderEffectStage(std::move(effectId)));
//     }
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

// lumalink::ConfiguredRenderEffectStage makeEffectStage(std::string effectId,
//                                                      std::vector<lumalink::RenderEffectParameterDto> parameters = {})
// {
//     return lumalink::makeConfiguredRenderEffectStage(std::move(effectId), std::move(parameters));
// }

// JsonObjectConst requireParameterObject(const JsonDocument& document)
// {
//     TEST_ASSERT_TRUE(document.as<JsonVariantConst>().is<JsonObjectConst>());
//     return document.as<JsonObjectConst>();
// }

// bool enqueueSegmentDisplay(NativeThreadSafeQueue<lumalink::RenderCommandBatch>& queue, std::string segmentKey, std::vector<lw::Color> colors)
// {
//     RenderCommandBatch commands;
//     commands.push_back(std::make_unique<SetSegmentDisplayRenderCommand>(std::move(segmentKey), std::move(colors)));
//     return queue.enqueue(std::move(commands));
// }

// bool ensureDebugOnlyOutputDescriptor(OutputFactory& outputFactory)
// {
//     if (outputFactory.findDescriptor("debug-only") != nullptr)
//     {
//         return true;
//     }

//     static lumalink::DebugOnlyOutputTypeDescriptor descriptor;
//     return outputFactory.registerOutputType(descriptor);
// }

// void addOutputs(RenderingManager& renderingManager, const OutputsConfig& outputsConfig)
// {
//     for (const OutputDefinition& outputConfig : outputsConfig.outputs)
//     {
//         TEST_ASSERT_TRUE(renderingManager.addOutput(outputConfig));
//     }
// }

// void addSegmentDefinitions(RenderingManager& renderingManager, const SegmentConfig& segmentConfig)
// {
//     for (const SegmentDefinitionConfig& segment : segmentConfig.segments)
//     {
//         TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(segment));
//     }
// }

// bool loopAfterQueueDrain(RenderPipeline& pipeline)
// {
//     const bool firstLoopRendered = pipeline.loop();
//     return firstLoopRendered || pipeline.loop();
// }

// void writeFile(lumalink::platform::filesystem::IFileSystem& filesystem, const std::string_view path,
//                const std::string_view content)
// {
//     TEST_ASSERT_TRUE(filesystem.mkdir("/config"));
//     lumalink::platform::filesystem::FileHandle file =
//         filesystem.open(path, lumalink::platform::filesystem::FileOpenMode::Write);
//     TEST_ASSERT_NOT_NULL(file.get());
//     TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(content.size()), static_cast<uint32_t>(file->write(content)));
//     file->close();
// }

// void writeRenderStateDocument(HostFsFixture& fixture, const std::string_view content)
// {
//     TEST_ASSERT_TRUE(fixture.filesystem().mkdir("/config/rendering"));
//     writeFile(fixture.filesystem(), "/config/rendering/render-state.json", content);
// }

// void writeDefaultCatalog(HostFsFixture& fixture)
// {
//     std::ostringstream content;
//     content << R"({
//     "version": 1,
//     "palettes": [
//         {
//             "id": "fallback",
//             "displayName": "Fallback",
//             "sortOrder": 20.0,
//             "source": {
//                 "stops": ")"
//             << lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF") << R"("
//             }
//         },
//         {
//             "id": "aurora",
//             "displayName": "Aurora",
//             "sortOrder": 10.0,
//             "source": {
//                 "stops": ")"
//             << lumalink::makeFullRangeStopPaletteSource("000033", "00FFCC") << R"("
//             }
//         }
//     ]
// })";

//     writeFile(fixture.filesystem(), "/config/default-palettes.json", content.str());
// }

// void writeGeneratorCatalog(HostFsFixture& fixture)
// {
//     std::ostringstream content;
//     content << R"({
//     "version": 1,
//     "palettes": [
//         {
//             "id": "fallback",
//             "displayName": "Fallback",
//             "sortOrder": 10.0,
//             "source": {
//                 "stops": ")"
//             << lumalink::makeFullRangeStopPaletteSource("000000", "FFFFFF") << R"("
//             }
//         },
//         {
//             "id": "cycle",
//             "displayName": "Cycle",
//             "sortOrder": 20.0,
//             "source": {
//                 "generatorId": "lw.random-cycle",
//                 "params": {
//                     "stopCount": 4,
//                     "seed": 1234,
//                     "cycleStep": 8
//                 }
//             }
//         }
//     ]
// })";

//     writeFile(fixture.filesystem(), "/config/default-palettes.json", content.str());
// }

// SegmentConfig makeSegmentTopologyConfig(const char* key, const char* outputKey, const uint32_t start,
//                                         const uint32_t length)
// {
//     SegmentConfig segmentConfig;
//     segmentConfig.segments.push_back(SegmentDefinitionConfig{
//         .title = key,
//         .key = key,
//         .curated = true,
//         .runs = {SegmentRunConfig{.outputKey = outputKey, .physicalStart = start, .physicalLength = length}},
//     });
//     return segmentConfig;
// }

// OutputsConfig makeOutputsConfig(const char* key, const uint32_t length)
// {
//     OutputsConfig outputsConfig;
//     outputsConfig.outputs.push_back(lumalink::test::makeStripOutputDefinition({
//         .key = key,
//         .type = "debug-only",
//         .length = length,
//         .pin = 2,
//     }));
//     return outputsConfig;
// }

// OutputsConfig makeMappedOutputsConfig()
// {
//     OutputsConfig outputsConfig;

//     outputsConfig.outputs.push_back(lumalink::test::makeStripOutputDefinition({
//         .key = "main",
//         .type = "debug-only",
//         .length = 8,
//         .pin = 2,
//     }));
//     outputsConfig.outputs.push_back(lumalink::test::makeStripOutputDefinition({
//         .key = "accent",
//         .type = "debug-only",
//         .length = 4,
//         .pin = 3,
//     }));
//     outputsConfig.outputs.push_back(lumalink::test::makeStripOutputDefinition({
//         .key = "lamp",
//         .type = "debug-only",
//         .length = 1,
//         .pin = 4,
//     }));

//     return outputsConfig;
// }

// SegmentConfig makeMappedSegmentConfig()
// {
//     SegmentConfig config;

//     SegmentDefinitionConfig front;
//     front.title = "Front Edge";
//     front.key = "front";
//     front.curated = true;
//     front.runs.push_back(SegmentRunConfig{
//         .outputKey = "main",
//         .physicalStart = 0,
//         .physicalLength = 3,
//     });
//     front.runs.push_back(SegmentRunConfig{
//         .outputKey = "main",
//         .physicalStart = 5,
//         .physicalLength = 2,
//     });
//     front.runs.push_back(SegmentRunConfig{
//         .outputKey = "lamp",
//         .physicalStart = 0,
//         .physicalLength = 1,
//     });

//     SegmentDefinitionConfig accent;
//     accent.title = "Accent Strip";
//     accent.key = "accent-zone";
//     accent.curated = true;
//     accent.runs.push_back(SegmentRunConfig{
//         .outputKey = "accent",
//         .physicalStart = 1,
//         .physicalLength = 3,
//     });

//     config.segments.push_back(std::move(front));
//     config.segments.push_back(std::move(accent));
//     return config;
// }

// SegmentConfig makeOverlappingMappedSegmentConfig()
// {
//     SegmentConfig config;

//     SegmentDefinitionConfig overlap;
//     overlap.title = "Overlap";
//     overlap.key = "overlap";
//     overlap.curated = true;
//     overlap.runs.push_back(SegmentRunConfig{
//         .outputKey = "main",
//         .physicalStart = 0,
//         .physicalLength = 3,
//     });
//     overlap.runs.push_back(SegmentRunConfig{
//         .outputKey = "main",
//         .physicalStart = 2,
//         .physicalLength = 3,
//     });

//     config.segments.push_back(std::move(overlap));
//     return config;
// }

// lumalink::render::EffectRegistration makeEffectRegistration(const char* effectId,
//                                                            lumalink::render::EffectInstanceFactory factory)
// {
//     lumalink::render::EffectRegistration registration;
//     registration.id = effectId;
//     registration.displayName = effectId;
//     registration.sourceModule = "test.render-pipeline";
//     registration.description = effectId;
//     registration.stageKind = lumalink::render::EffectStageKind::Source;
//     registration.getJsonSchema = []() -> JsonDocument { return lumalink::render::makeEmptyEffectParameterSchema(); };
//     registration.factory = std::move(factory);
//     return registration;
// }

// std::string makeCatalogSource(std::string_view paletteId)
// {
//     return std::string(paletteId);
// }

// lumalink::RuntimePaletteHandle buildResolvedPalette(const PaletteCatalogStore& paletteManager,
//                                                    std::string_view paletteId)
// {
//     if (paletteId == "aurora")
//     {
//         return paletteManager.createPalette(makeStaticPaletteStops());
//     }

//     if (paletteId == "cycle")
//     {
//         return paletteManager.createPalette(RandomCyclePaletteId);
//     }

//     return paletteManager.createPalette(makeCatalogSource(paletteId));
// }

// } // namespace

// void test_render_pipeline_renders_on_fixed_tick_schedule()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     CountingEffect* countingEffectPtr = nullptr;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
//                                                                          [&countingEffectPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(10);
//                                                                              countingEffectPtr = effect.get();
//                                                                              return effect;
//                                                                          })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     const auto& runtimeSegmentsAfterFirstRender = lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline);
//     const auto runtimeSegmentAfterFirstRender = runtimeSegmentsAfterFirstRender.find("main");
//     TEST_ASSERT_TRUE(runtimeSegmentAfterFirstRender != runtimeSegmentsAfterFirstRender.end());
//     TEST_ASSERT_EQUAL_UINT32(11, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

//     for (int i = 0; i < 9; ++i)
//         TEST_ASSERT_FALSE(pipeline.loop());
//     TEST_ASSERT_EQUAL_UINT32(11, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_EQUAL_UINT32(21, runtimeSegmentAfterFirstRender->second.nextEligibleFrameIndex);

//     for (int i = 0; i < 9; ++i)
//         TEST_ASSERT_FALSE(pipeline.loop());
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_EQUAL_UINT32(3, countingEffectPtr->renderCount);
//     TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->lastRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(3, busPtr->showCount());
// }

// void test_render_pipeline_renders_multiple_registered_segments_per_frame()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "main-solid", []() { return std::make_unique<SolidColorEffect>(lw::Color{1000, 0, 0, 0, 0}, 10); })));
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "accent-solid", []() { return std::make_unique<SolidColorEffect>(lw::Color{0, 2000, 0, 0, 0}, 20); })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* mainBusPtr = adoptFakeBus(pipeline, "main", 2);
//     FakePixelBus* accentBusPtr = adoptFakeBus(pipeline, "accent", 2);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "main-solid")));
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("accent", "aurora", "accent-solid")));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const lw::Color mainColor{1000, 0, 0, 0, 0};
//     const lw::Color accentColor{0, 2000, 0, 0, 0};
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == mainColor);
//     TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
//     TEST_ASSERT_TRUE(accentBusPtr->pixels()[1] == accentColor);

//     for (int i = 0; i < 9; ++i)
//         (void)pipeline.loop();
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == mainColor);
//     TEST_ASSERT_TRUE(accentBusPtr->pixels()[0] == accentColor);
// }

// void test_render_pipeline_keeps_rendering_when_output_is_busy()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     auto bus = std::make_unique<FakePixelBus>(2);
//     FakePixelBus* busPtr = bus.get();
//     busPtr->setReady(false);
//     CountingEffect* countingEffectPtr = nullptr;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
//                                                                          [&countingEffectPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(10);
//                                                                              countingEffectPtr = effect.get();
//                                                                              return effect;
//                                                                          })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     busPtr = adoptFakeBus(pipeline, "main", std::move(bus));
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "counting")));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     for (int i = 0; i < 9; ++i)
//         (void)pipeline.loop();
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_EQUAL_UINT32(2, countingEffectPtr->renderCount);
//     TEST_ASSERT_EQUAL_UINT32(0, busPtr->showCount());
// }

// void test_render_pipeline_skips_rendering_for_disabled_segments()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     CountingEffect* countingEffectPtr = nullptr;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
//                                                                          [&countingEffectPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(1);
//                                                                              countingEffectPtr = effect.get();
//                                                                              return effect;
//                                                                          })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);

//     ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "counting");
//     configuredSegment.enabled = false;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_NOT_NULL(countingEffectPtr);
//     TEST_ASSERT_EQUAL_UINT32(0, countingEffectPtr->renderCount);
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == lw::Color{});
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == lw::Color{});
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == lw::Color{});
// }

// void test_render_pipeline_clears_pixels_when_segment_transitions_to_disabled()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "solid-red", []() { return std::make_unique<SolidColorEffect>(lw::Color{2000, 0, 0, 0, 0}, 16); })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);
//     const lw::Color expectedColor{2000, 0, 0, 0, 0};

//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "solid-red")));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expectedColor);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expectedColor);

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.enabled = false;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == lw::Color{});
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == lw::Color{});
// }

// void test_render_pipeline_renders_again_after_segment_transitions_to_enabled()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     CountingEffect* countingEffectPtr = nullptr;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("counting",
//                                                                          [&countingEffectPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(1);
//                                                                              countingEffectPtr = effect.get();
//                                                                              return effect;
//                                                                          })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

//     ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "counting");
//     configuredSegment.enabled = false;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_NOT_NULL(countingEffectPtr);
//     TEST_ASSERT_EQUAL_UINT32(0, countingEffectPtr->renderCount);
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == lw::Color{});

//     configuredSegment.enabled = true;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(configuredSegment)));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_EQUAL_UINT32(1, countingEffectPtr->renderCount);
//     const lw::Color expectedFirstRender{1, 0, 0, 0, 0};
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expectedFirstRender);
// }

// void test_render_pipeline_samples_selected_static_palette_through_default_effect()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     std::array<lw::Color, 3> expected{};
//     lumalink::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
//     TEST_ASSERT_TRUE(static_cast<bool>(aurora));
//     const size_t initialPhaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(1U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, initialPhaseIndex, expected));
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
// }

// void test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "solid-red", []() { return std::make_unique<SolidColorEffect>(lw::Color{65535, 0, 0, 0, 0}, 10); })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "solid-red")));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const lw::Color red{65535, 0, 0, 0, 0};
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == red);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == red);
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == red);

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages = {makeEffectStage("")};
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     std::vector<lw::Color> expected(3);
//     lumalink::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
//     TEST_ASSERT_TRUE(static_cast<bool>(aurora));
//     const size_t phaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(3U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, phaseIndex, expected));

//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
// }

// void test_render_pipeline_accepts_filter_only_effect_stage_sequences()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     renderingManager.bindEffectManager(effectManager);
//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     auto overlayHalf = makeEffectRegistration("overlay-half", []()
//                                               { return std::make_unique<lumalink::effects::IntensityInTimeOverlay>(); });
//     overlayHalf.stageKind = lumalink::render::EffectStageKind::Filter;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayHalf)));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages = {
//         lumalink::makeConfiguredRenderEffectStage("overlay-half")};
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const auto runtimeSegmentIterator = lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).find("main");
//     TEST_ASSERT_TRUE(runtimeSegmentIterator != lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).end());
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegmentIterator->second.effectStages.size()));
//     TEST_ASSERT_NOT_NULL(runtimeSegmentIterator->second.effectStages[0].get());
//     TEST_ASSERT_EQUAL_UINT32(1, busPtr->showCount());
// }

// void test_render_pipeline_delete_stage_mutation_shifts_remaining_stages()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "stage-0", []() { return std::make_unique<SolidColorEffect>(lw::Color{1000, 0, 0, 0, 0}, 10); })));
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "stage-1", []() { return std::make_unique<SolidColorEffect>(lw::Color{0, 1000, 0, 0, 0}, 10); })));
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "stage-2", []() { return std::make_unique<SolidColorEffect>(lw::Color{0, 0, 1000, 0, 0}, 10); })));
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "stage-3", []() { return std::make_unique<SolidColorEffect>(lw::Color{1000, 1000, 0, 0, 0}, 10); })));

//     NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue;
//     OutputFactory outputFactory;
//     RenderPipeline pipeline(queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

//     ConfiguredRenderSegmentState segment = makeConfiguredSegment("main", "aurora", "stage-0");
//     segment.effectStages.push_back(makeEffectStage("stage-1"));
//     segment.effectStages.push_back(makeEffectStage("stage-2"));
//     segment.effectStages.push_back(makeEffectStage("stage-3"));

//     TEST_ASSERT_TRUE(
//         lumalink::RenderPipelineTestAccess::applyCommand(pipeline, AddSegmentRenderCommand(segment, std::nullopt)));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::applyCommand(
//         pipeline, lumalink::DeleteSegmentEffectStageRenderCommand("main", 1U)));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::applyCommand(
//         pipeline, lumalink::DeleteSegmentEffectStageRenderCommand("main", 1U)));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::applyCommand(
//         pipeline, lumalink::DeleteSegmentEffectStageRenderCommand("main", 1U)));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const auto runtimeSegmentIterator = lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).find("main");
//     TEST_ASSERT_TRUE(runtimeSegmentIterator != lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).end());
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegmentIterator->second.effectStages.size()));
//     TEST_ASSERT_NOT_NULL(runtimeSegmentIterator->second.effectStages[0].get());
//     const lw::Color stage0Color{1000, 0, 0, 0, 0};
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == stage0Color);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == stage0Color);
// }

// void test_render_pipeline_applies_global_brightness_to_existing_and_new_outputs()
// {
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue;
//     OutputFactory outputFactory;
//     RenderPipeline pipeline(queue, outputFactory, effectManager, paletteManager);

//     FakePixelBus* mainBus = adoptFakeBus(pipeline, "main", 2);
//     TEST_ASSERT_EQUAL_UINT32(lw::Color::MaxComponent, mainBus->brightness());

//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::applyCommand(
//         pipeline, SetGlobalBrightnessRenderCommand(static_cast<lw::Color::ComponentType>(77))));
//     TEST_ASSERT_EQUAL_UINT32(77, mainBus->brightness());

//     auto accentBus = std::make_unique<FakePixelBus>(1);
//     FakePixelBus* accentBusPtr = accentBus.get();
//     accentBus->setBrightness(12);
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "accent", std::move(accentBus)));

//     TEST_ASSERT_EQUAL_UINT32(12, accentBusPtr->brightness());
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::applyCommand(
//         pipeline, SetGlobalBrightnessRenderCommand(static_cast<lw::Color::ComponentType>(91))));
//     TEST_ASSERT_EQUAL_UINT32(91, mainBus->brightness());
//     TEST_ASSERT_EQUAL_UINT32(91, accentBusPtr->brightness());
// }

// void test_render_pipeline_switches_effect_instances_when_selection_changes()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     renderingManager.bindEffectManager(effectManager);
//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     CountingEffect* effectAPtr = nullptr;
//     CountingEffect* effectBPtr = nullptr;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("count-a",
//                                                                          [&effectAPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(10);
//                                                                              effectAPtr = effect.get();
//                                                                              return effect;
//                                                                          })));
//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration("count-b",
//                                                                          [&effectBPtr]()
//                                                                          {
//                                                                              auto effect =
//                                                                                  std::make_unique<CountingEffect>(10);
//                                                                              effectBPtr = effect.get();
//                                                                              return effect;
//                                                                          })));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     adoptFakeBus(pipeline, "main", 2);
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "count-a")));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_NOT_NULL(effectAPtr);
//     TEST_ASSERT_EQUAL_UINT32(1, effectAPtr->renderCount);

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages = {makeEffectStage("count-b")};
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_NOT_NULL(effectBPtr);
//     TEST_ASSERT_EQUAL_UINT32(1, effectBPtr->renderCount);
// }

// void test_render_pipeline_applies_overlay_after_base_effect()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "solid-red", []() { return std::make_unique<SolidColorEffect>(lw::Color{2000, 0, 0, 0, 0}, 16); })));
//     auto overlayHalf = makeEffectRegistration("overlay-half", []()
//                                               { return std::make_unique<lumalink::effects::IntensityInTimeOverlay>(); });
//     overlayHalf.stageKind = lumalink::render::EffectStageKind::Filter;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayHalf)));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

//     ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "solid-red");
//     configuredSegment.effectStages.push_back(makeEffectStage(
//         "overlay-half",
//         {
//             lumalink::RenderEffectParameterDto{.id = "cycleDurationSeconds", .value = 0.0f},
//             lumalink::RenderEffectParameterDto{.id = "minimumLevel", .value = 0.5f},
//             lumalink::RenderEffectParameterDto{.id = "maximumLevel", .value = 0.5f},
//             lumalink::RenderEffectParameterDto{.id = "waveform", .value = std::string{"sine"}},
//         }));

//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const lw::Color expected{1000, 0, 0, 0, 0};
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected);
// }

// void test_render_pipeline_applies_overlay_phase_offset_fraction()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     TEST_ASSERT_TRUE(effectManager.registerEffect(makeEffectRegistration(
//         "solid-red", []() { return std::make_unique<SolidColorEffect>(lw::Color{2000, 0, 0, 0, 0}, 16); })));
//     auto overlayShifted = makeEffectRegistration(
//         "overlay-shifted", []() { return std::make_unique<lumalink::effects::IntensityInSpaceOverlay>(); });
//     overlayShifted.stageKind = lumalink::render::EffectStageKind::Filter;
//     TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(overlayShifted)));

//     OutputFactory outputFactory;
//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 2);

//     ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "solid-red");
//     configuredSegment.effectStages.push_back(makeEffectStage(
//         "overlay-shifted",
//         {
//             lumalink::RenderEffectParameterDto{.id = "driftDurationSeconds", .value = 0.0f},
//             lumalink::RenderEffectParameterDto{.id = "phaseOffsetFraction", .value = 0.5f},
//             lumalink::RenderEffectParameterDto{.id = "minimumLevel", .value = 0.0f},
//             lumalink::RenderEffectParameterDto{.id = "maximumLevel", .value = 1.0f},
//             lumalink::RenderEffectParameterDto{.id = "waveform", .value = std::string{"triangle"}},
//         }));

//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const lw::Color foreground{2000, 0, 0, 0, 0};
//     const lw::Color background{};
//     const lw::Color expected0 =
//         blendColor(foreground, background,
//                    computeSpaceOverlayLevel(0U, 2U, 0U, 0U, lumalink::effects::waveform_engine::Waveform::Triangle, 0.5f));
//     const lw::Color expected1 =
//         blendColor(foreground, background,
//                    computeSpaceOverlayLevel(1U, 2U, 0U, 0U, lumalink::effects::waveform_engine::Waveform::Triangle, 0.5f));
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected0);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected1);
// }

// void test_rendering_manager_publishes_related_segment_mutations_as_single_batch()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

//     renderQueue.queue.clear();

//     std::vector<lumalink::RenderEffectParameterDto> parameters;
//     parameters.push_back(lumalink::RenderEffectParameterDto{.id = "speed", .value = int32_t{42}});

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages = {makeEffectStage("effects.custom", parameters)};
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

//     RenderCommandBatch commands;
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[0]->typeCode()));
//     const auto* effectStageCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[0].get());
//     TEST_ASSERT_EQUAL_STRING("main", effectStageCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(0, effectStageCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.custom", effectStageCommand->effectStage.requestedEffectId.c_str());
//     const JsonObjectConst effectStageParameters = requireParameterObject(effectStageCommand->effectStage.parameterValues);
//     TEST_ASSERT_EQUAL_UINT32(1, effectStageParameters.size());
//     TEST_ASSERT_EQUAL_INT32(42, effectStageParameters["speed"] | 0);
//     TEST_ASSERT_FALSE(renderQueue.queue.tryDequeue(commands));
// }

// void test_rendering_manager_begin_preserves_effect_parameters_when_normalization_fails()
// {
//         HostFsFixture fixture;
//         writeDefaultCatalog(fixture);
//         writeRenderStateDocument(fixture, R"({
//     "segments": [
//         {
//             "segmentKey": "main",
//             "enabled": true,
//             "renderMode": "effect",
//             "paletteSource": "aurora",
//             "paletteParameters": {},
//             "effectStages": [
//                 {
//                     "effectId": "effects.test.bool",
//                     "parameters": {
//                         "flag": "true"
//                     },
//                     "enabled": true
//                 }
//             ]
//         }
//     ]
// })");

//         ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//         EffectManager effectManager;
//         RenderingManager renderingManager(configurationManager);

//         auto registration = makeEffectRegistration("effects.test.bool", []() { return std::make_unique<CountingEffect>(); });
//         TEST_ASSERT_TRUE(effectManager.registerEffect(std::move(registration)));

//         renderingManager.bindEffectManager(effectManager);
//         TEST_ASSERT_TRUE(renderingManager.begin());

//         const ConfiguredRenderSegmentState segment = requireConfiguredSegment(renderingManager, "main");
//         TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segment.effectStages.size()));
//         TEST_ASSERT_EQUAL_STRING("effects.test.bool", segment.effectStages[0].requestedEffectId.c_str());
//         const JsonObjectConst parameterValues = requireParameterObject(segment.effectStages[0].parameterValues);
//         TEST_ASSERT_EQUAL_UINT32(1, parameterValues.size());
//         TEST_ASSERT_EQUAL_STRING("true", parameterValues["flag"] | "");
// }

// void test_rendering_manager_publishes_segment_enabled_mutation_as_render_command()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));

//     renderQueue.queue.clear();

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.enabled = false;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

//     RenderCommandBatch commands;
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEnabled),
//                             static_cast<uint8_t>(commands[0]->typeCode()));

//     const auto* enabledCommand = static_cast<const SetSegmentEnabledRenderCommand*>(commands[0].get());
//     TEST_ASSERT_EQUAL_STRING("main", enabledCommand->segmentKey.c_str());
//     TEST_ASSERT_FALSE(enabledCommand->enabled);
// }

// void test_rendering_manager_set_segment_effect_stages_preserves_stage_order()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());

//     ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("main", "aurora", "effects.original");
//     configuredSegment.effectStages.push_back(makeEffectStage(
//         "effects.overlay.original", {lumalink::RenderEffectParameterDto{.id = "minimum_level", .value = 0.2f}}));
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(configuredSegment)));

//     renderQueue.queue.clear();

//     std::vector<lumalink::ConfiguredRenderEffectStage> replacementStages;
//     replacementStages.push_back(makeEffectStage(
//         "effects.replacement", {lumalink::RenderEffectParameterDto{.id = "speed", .value = int32_t{7}}}));
//     replacementStages.push_back(makeEffectStage(
//         "effects.overlay.replacement", {lumalink::RenderEffectParameterDto{.id = "minimum_level", .value = 0.6f}}));

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages = replacementStages;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

//     RenderCommandBatch commands;
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
//                             static_cast<uint8_t>(commands[0]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
//                             static_cast<uint8_t>(commands[1]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[2]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[3]->typeCode()));

//     const auto* sourceCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[2].get());
//     const auto* overlayCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[3].get());
//     TEST_ASSERT_EQUAL_STRING("main", sourceCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(0, sourceCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.replacement", sourceCommand->effectStage.requestedEffectId.c_str());
//     TEST_ASSERT_EQUAL_INT32(7, requireParameterObject(sourceCommand->effectStage.parameterValues)["speed"] | 0);
//     TEST_ASSERT_EQUAL_STRING("main", overlayCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(1, overlayCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.overlay.replacement", overlayCommand->effectStage.requestedEffectId.c_str());
//     TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.6f,
//                              requireParameterObject(overlayCommand->effectStage.parameterValues)["minimum_level"] | 0.0f);
// }

// void test_rendering_manager_publishes_overlay_mutations_as_segment_snapshots()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora", "effects.custom")));

//     renderQueue.queue.clear();

//     std::vector<lumalink::RenderEffectParameterDto> parameters;
//     parameters.push_back(lumalink::RenderEffectParameterDto{.id = "minimum_level", .value = 0.25f});

//     ConfiguredRenderSegmentState updatedSegment = requireConfiguredSegment(renderingManager, "main");
//     updatedSegment.effectStages.push_back(makeEffectStage("effects.overlay", parameters));
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(std::move(updatedSegment)));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));

//     RenderCommandBatch commands;
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[0]->typeCode()));

//     const auto* effectStageCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[0].get());
//     TEST_ASSERT_EQUAL_STRING("main", effectStageCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(1, effectStageCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.overlay", effectStageCommand->effectStage.requestedEffectId.c_str());
//     TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.25f,
//                              requireParameterObject(effectStageCommand->effectStage.parameterValues)["minimum_level"] | 0.0f);
// }

// void test_rendering_manager_emits_self_sufficient_runtime_mutation_commands()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeOutputsConfig("main", 4));
//     addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("front", "main", 1, 3));

//     renderQueue.queue.clear();

//     const ConfiguredRenderSegmentState configuredSegment = makeConfiguredSegment("front", "aurora", "effects.demo");
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(configuredSegment));
//     TEST_ASSERT_TRUE(renderQueue.queue.count() >= 1U);

//     RenderCommandBatch commands;
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_TRUE(static_cast<uint32_t>(commands.size()) >= 1U);

//     const AddSegmentRenderCommand* addSegmentCommand = nullptr;
//     const lumalink::SetSegmentPaletteRenderCommand* paletteCommand = nullptr;
//     std::vector<const lumalink::SetSegmentEffectStageRenderCommand*> effectStageCommands;
//     std::vector<const lumalink::DeleteSegmentEffectStageRenderCommand*> deleteEffectStageCommands;

//     for (const auto& command : commands)
//     {
//         switch (command->typeCode())
//         {
//             case RenderCommandType::AddSegment:
//                 addSegmentCommand = static_cast<const AddSegmentRenderCommand*>(command.get());
//                 break;

//             case RenderCommandType::SetSegmentPalette:
//                 paletteCommand = static_cast<const lumalink::SetSegmentPaletteRenderCommand*>(command.get());
//                 break;

//             case RenderCommandType::SetSegmentEffectStage:
//                 effectStageCommands.push_back(
//                     static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(command.get()));
//                 break;

//             case RenderCommandType::DeleteSegmentEffectStage:
//                 deleteEffectStageCommands.push_back(
//                     static_cast<const lumalink::DeleteSegmentEffectStageRenderCommand*>(command.get()));
//                 break;

//             default:
//                 break;
//         }
//     }

//     if (addSegmentCommand != nullptr)
//     {
//         TEST_ASSERT_EQUAL_STRING("front", addSegmentCommand->configuredSegment.segmentKey.c_str());
//         TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(configuredSegment.renderMode),
//                                 static_cast<uint8_t>(addSegmentCommand->configuredSegment.renderMode));
//         TEST_ASSERT_TRUE(addSegmentCommand->configuredSegment.paletteSource == configuredSegment.paletteSource);
//         TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(addSegmentCommand->configuredSegment.effectStages.size()));
//         TEST_ASSERT_EQUAL_STRING("effects.demo",
//                                  addSegmentCommand->configuredSegment.effectStages[0].requestedEffectId.c_str());
//         TEST_ASSERT_TRUE(addSegmentCommand->segmentDefinition.has_value());
//         TEST_ASSERT_EQUAL_STRING("front", addSegmentCommand->segmentDefinition->key.c_str());
//     }
//     else
//     {
//         TEST_ASSERT_NOT_NULL(paletteCommand);
//         TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectStageCommands.size()));
//         TEST_ASSERT_TRUE(deleteEffectStageCommands.empty());
//         TEST_ASSERT_EQUAL_STRING("front", paletteCommand->segmentKey.c_str());
//         TEST_ASSERT_TRUE(paletteCommand->paletteSource == configuredSegment.paletteSource);
//         TEST_ASSERT_EQUAL_STRING("front", effectStageCommands[0]->segmentKey.c_str());
//         TEST_ASSERT_EQUAL_UINT32(0, effectStageCommands[0]->stageIndex);
//         TEST_ASSERT_EQUAL_STRING("effects.demo", effectStageCommands[0]->effectStage.requestedEffectId.c_str());
//     }

//     const std::vector<lw::Color> colors{
//         lw::Color{1, 2, 3, 0, 0},
//         lw::Color{4, 5, 6, 0, 0},
//         lw::Color{7, 8, 9, 0, 0},
//     };

//     TEST_ASSERT_TRUE(enqueueSegmentDisplay(renderQueue.queue, "front", colors));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderQueue.queue.count()));
//     TEST_ASSERT_TRUE(renderQueue.queue.tryDequeue(commands));
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentDisplay),
//                             static_cast<uint8_t>(commands[0]->typeCode()));

//     const auto* displayCommand = static_cast<const SetSegmentDisplayRenderCommand*>(commands[0].get());
//     TEST_ASSERT_EQUAL_STRING("front", displayCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(colors.size()),
//                              static_cast<uint32_t>(displayCommand->colors.size()));
//     TEST_ASSERT_TRUE(displayCommand->colors == colors);
// }

// void test_render_pipeline_consumes_external_display_during_queue_drain()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeOutputsConfig("main", 4));
//     addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("front", "main", 0, 3));
//     renderQueue.queue.clear();

//     ConfiguredRenderSegmentState externalSegment = makeConfiguredSegment("front", "aurora", "");
//     externalSegment.renderMode = lumalink::SegmentRenderMode::External;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(externalSegment));

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 4);

//     const std::vector<lw::Color> colors{
//         lw::Color{10, 20, 30, 0, 0},
//         lw::Color{40, 50, 60, 0, 0},
//         lw::Color{70, 80, 90, 0, 0},
//     };

//     TEST_ASSERT_TRUE(enqueueSegmentDisplay(renderQueue.queue, "front", colors));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == colors[0]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == colors[1]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == colors[2]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[3] == lw::Color{});
//     TEST_ASSERT_EQUAL_UINT32(1, busPtr->showCount());
// }

// void test_render_pipeline_renders_output_backed_segment_after_explicit_activation()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));
//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeOutputsConfig("main", 3));
//     renderQueue.queue.clear();

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 3);
//     addSegmentDefinitions(renderingManager, makeSegmentTopologyConfig("main", "main", 0, 3));
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeConfiguredSegment("main", "aurora")));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     std::array<lw::Color, 3> expected{};
//     lumalink::RuntimePaletteHandle aurora = buildResolvedPalette(paletteManager, "aurora");
//     TEST_ASSERT_TRUE(static_cast<bool>(aurora));
//     const size_t activatedPhaseIndex = lumalink::effects::computeTickPalettePhaseIndex(
//         makeTimingContext(1U, 0U), lumalink::effects::rateFromCycleDurationSeconds(
//                                        lumalink::effects::FillEffect::DefaultScrollDurationSeconds));
//     TEST_ASSERT_EQUAL_UINT32(3, lw::colors::palettes::samplePalette(*aurora, activatedPhaseIndex, expected));
//     TEST_ASSERT_TRUE(busPtr->pixels()[0] == expected[0]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[1] == expected[1]);
//     TEST_ASSERT_TRUE(busPtr->pixels()[2] == expected[2]);
// }

// void test_render_pipeline_tracks_curated_segment_definition_transitions_without_state_repair()
// {
//     HostFsFixture fixture;
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeOutputsConfig("main", 4));
//     renderQueue.queue.clear();

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     (void)adoptFakeBus(pipeline, "main", 4);

//     SegmentDefinitionConfig definition;
//     definition.title = "Front";
//     definition.key = "front";
//     definition.curated = false;
//     definition.runs.push_back(SegmentRunConfig{
//         .outputKey = "main",
//         .physicalStart = 0,
//         .physicalLength = 4,
//     });

//     TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
//     TEST_ASSERT_FALSE(pipeline.loop());
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());

//     definition.curated = true;
//     TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const auto& curatedRuntimeSegments = lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline);
//     const auto curatedRuntimeSegment = curatedRuntimeSegments.find("front");
//     TEST_ASSERT_TRUE(curatedRuntimeSegment != curatedRuntimeSegments.end());
//     TEST_ASSERT_FALSE(curatedRuntimeSegment->second.enabled);
//     TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(curatedRuntimeSegment->second.pixels.size()));

//     definition.curated = false;
//     TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());

//     definition.curated = true;
//     TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(definition));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_EQUAL_UINT32(
//         1, static_cast<uint32_t>(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).size()));

//     TEST_ASSERT_TRUE(renderingManager.removeSegmentDefinition("front"));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
// }

// void test_render_pipeline_clears_pixels_when_standalone_segment_is_removed()
// {
//     HostFsFixture fixture;
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;

//     TEST_ASSERT_TRUE(renderingManager.begin());

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     FakePixelBus* busPtr = adoptFakeBus(pipeline, "main", 5);

//     ConfiguredRenderSegmentState segment = makeConfiguredSegment("main", "");
//     segment.renderMode = lumalink::SegmentRenderMode::External;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

//     const std::vector<lw::Color> colors{
//         lw::Color{1, 2, 3, 0, 0},    lw::Color{4, 5, 6, 0, 0},    lw::Color{7, 8, 9, 0, 0},
//         lw::Color{10, 11, 12, 0, 0}, lw::Color{13, 14, 15, 0, 0},
//     };

//     TEST_ASSERT_TRUE(enqueueSegmentDisplay(renderQueue.queue, "main", colors));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     for (std::size_t index = 0; index < colors.size(); ++index)
//     {
//         TEST_ASSERT_TRUE(busPtr->pixels()[index] == colors[index]);
//     }

//     TEST_ASSERT_TRUE(renderingManager.removeSegment("main"));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     for (std::size_t index = 0; index < colors.size(); ++index)
//     {
//         TEST_ASSERT_TRUE(busPtr->pixels()[index] == lw::Color{});
//     }

//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
//     TEST_ASSERT_EQUAL_UINT32(2, busPtr->showCount());
// }

// void test_render_pipeline_clears_pixels_when_mapped_segment_definition_is_removed()
// {
//     HostFsFixture fixture;
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeMappedOutputsConfig());
//     addSegmentDefinitions(renderingManager, makeMappedSegmentConfig());
//     renderQueue.queue.clear();

//     auto mainBus = std::make_unique<FakePixelBus>(8);
//     FakePixelBus* mainBusPtr = mainBus.get();
//     auto lampBus = std::make_unique<FakePixelBus>(1);
//     FakePixelBus* lampBusPtr = lampBus.get();

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "lamp", std::move(lampBus)));

//     ConfiguredRenderSegmentState segment = makeConfiguredSegment("front", "");
//     segment.renderMode = lumalink::SegmentRenderMode::External;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

//     const std::vector<lw::Color> colors{
//         lw::Color{1, 2, 3, 0, 0},    lw::Color{4, 5, 6, 0, 0},    lw::Color{7, 8, 9, 0, 0},
//         lw::Color{10, 11, 12, 0, 0}, lw::Color{13, 14, 15, 0, 0}, lw::Color{16, 17, 18, 0, 0},
//     };

//     TEST_ASSERT_TRUE(enqueueSegmentDisplay(renderQueue.queue, "front", colors));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == colors[0]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == colors[1]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[2] == colors[2]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[3] == lw::Color{});
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[4] == lw::Color{});
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[5] == colors[3]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[6] == colors[4]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[7] == lw::Color{});
//     TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == colors[5]);

//     TEST_ASSERT_TRUE(renderingManager.removeSegmentDefinition("front"));
//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     for (const uint32_t index : {0U, 1U, 2U, 5U, 6U, 7U})
//     {
//         TEST_ASSERT_TRUE(mainBusPtr->pixels()[index] == lw::Color{});
//     }

//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[3] == lw::Color{});
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[4] == lw::Color{});
//     TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == lw::Color{});
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
//     TEST_ASSERT_EQUAL_UINT32(2, mainBusPtr->showCount());
//     TEST_ASSERT_EQUAL_UINT32(2, lampBusPtr->showCount());
// }

// void test_render_pipeline_concatenates_segment_runs_into_external_surface()
// {
//     HostFsFixture fixture;
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeMappedOutputsConfig());
//     addSegmentDefinitions(renderingManager, makeMappedSegmentConfig());
//     renderQueue.queue.clear();

//     auto mainBus = std::make_unique<FakePixelBus>(8);
//     FakePixelBus* mainBusPtr = mainBus.get();
//     auto lampBus = std::make_unique<FakePixelBus>(1);
//     FakePixelBus* lampBusPtr = lampBus.get();

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "lamp", std::move(lampBus)));

//     ConfiguredRenderSegmentState segment = makeConfiguredSegment("front", "");
//     segment.renderMode = lumalink::SegmentRenderMode::External;
//     TEST_ASSERT_TRUE(renderingManager.upsertSegment(segment));

//     const std::vector<lw::Color> colors{
//         lw::Color{1, 2, 3, 4, 5},      lw::Color{6, 7, 8, 9, 10},     lw::Color{11, 12, 13, 14, 15},
//         lw::Color{16, 17, 18, 19, 20}, lw::Color{21, 22, 23, 24, 25}, lw::Color{26, 27, 28, 29, 30},
//     };
//     TEST_ASSERT_TRUE(enqueueSegmentDisplay(renderQueue.queue, "front", colors));

//     TEST_ASSERT_TRUE(loopAfterQueueDrain(pipeline));

//     const auto& runtimeSegments = lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline);
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(runtimeSegments.size()));
//     const auto runtimeSegment = runtimeSegments.find("front");
//     TEST_ASSERT_TRUE(runtimeSegment != runtimeSegments.end());
//     TEST_ASSERT_EQUAL_UINT32(6, static_cast<uint32_t>(runtimeSegment->second.pixels.size()));
//     TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(runtimeSegment->second.outputKeys.size()));
//     TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[0] == "main");
//     TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[1] == "main");
//     TEST_ASSERT_TRUE(runtimeSegment->second.outputKeys[2] == "lamp");

//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[0] == colors[0]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[1] == colors[1]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[2] == colors[2]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[5] == colors[3]);
//     TEST_ASSERT_TRUE(mainBusPtr->pixels()[6] == colors[4]);
//     TEST_ASSERT_TRUE(lampBusPtr->pixels()[0] == colors[5]);
// }

// void test_render_pipeline_rejects_overlapping_segment_runs()
// {
//     HostFsFixture fixture;
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderingManager renderingManager(configurationManager);
//     RenderQueueFixture renderQueue(renderingManager);
//     OutputFactory outputFactory;
//     ServiceRegistry services;
//     OutputsModule outputsModule;

//     services.set(ServiceRegistry::OutputFactoryServiceTag, &outputFactory);
//     TEST_ASSERT_TRUE(ensureDebugOnlyOutputDescriptor(outputFactory));
//     TEST_ASSERT_TRUE(outputsModule.initialize(services));
//     renderingManager.bindOutputFactory(outputFactory);
//     TEST_ASSERT_TRUE(renderingManager.begin());
//     addOutputs(renderingManager, makeOutputsConfig("main", 8));

//     const SegmentConfig overlappingConfig = makeOverlappingMappedSegmentConfig();
//     TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(overlappingConfig.segments.size()));
//     TEST_ASSERT_FALSE(renderingManager.addSegmentDefinition(overlappingConfig.segments.front()));
//     renderQueue.queue.clear();

//     auto mainBus = std::make_unique<FakePixelBus>(8);

//     RenderPipeline pipeline(renderQueue.queue, outputFactory, effectManager, paletteManager);
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::adoptOutputBus(pipeline, "main", std::move(mainBus)));

//     ConfiguredRenderSegmentState segment = makeConfiguredSegment("overlap", "");
//     segment.renderMode = lumalink::SegmentRenderMode::External;
//     TEST_ASSERT_FALSE(renderingManager.upsertSegment(segment));

//     TEST_ASSERT_FALSE(pipeline.loop());
//     TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(pipeline).empty());
// }

// void test_base_effect_keeps_timing_separate_from_runtime_state()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;

//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

//     std::array<lw::Color, 2> firstPixels{};
//     std::array<lw::PixelView<lw::Color>::ChunkType, 1> firstChunks{{{firstPixels.data(), firstPixels.size()}}};
//     lw::PixelView<lw::Color> firstView(
//         std::span<lw::PixelView<lw::Color>::ChunkType>(firstChunks.data(), firstChunks.size()));
//     lumalink::RuntimePaletteHandle palette = buildResolvedPalette(paletteManager, "aurora");
//     TEST_ASSERT_TRUE(static_cast<bool>(palette));

//     LifecycleTrackingEffect effect(10);

//     effect.render(firstView, *palette, makeTimingContext(0U, 0U));
//     const uint32_t firstScheduleHintTicks = effect.computeScheduleHint(makeTimingContext(0U, 0U));

//     TEST_ASSERT_EQUAL_UINT32(10, firstScheduleHintTicks);
//     TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
//     TEST_ASSERT_EQUAL_UINT32(1, effect.renderCalls);
//     TEST_ASSERT_EQUAL_UINT32(0, effect.lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(0, effect.lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(0, effect.lastTickDelta);
//     TEST_ASSERT_EQUAL_UINT32(2, effect.lastRenderedLength);
//     TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedScheduleHintTicks);

//     std::array<lw::Color, 5> secondPixels{};
//     std::array<lw::PixelView<lw::Color>::ChunkType, 1> secondChunks{{{secondPixels.data(), secondPixels.size()}}};
//     lw::PixelView<lw::Color> secondView(
//         std::span<lw::PixelView<lw::Color>::ChunkType>(secondChunks.data(), secondChunks.size()));

//     effect.render(secondView, *palette, makeTimingContext(1U, 1U));
//     const uint32_t secondScheduleHintTicks = effect.computeScheduleHint(makeTimingContext(1U, 1U));

//     TEST_ASSERT_EQUAL_UINT32(1, effect.beginCalls);
//     TEST_ASSERT_EQUAL_UINT32(2, effect.renderCalls);
//     TEST_ASSERT_EQUAL_UINT32(1, effect.lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(1, effect.lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(0, effect.lastTickDelta);
//     TEST_ASSERT_EQUAL_UINT32(5, effect.lastRenderedLength);
//     TEST_ASSERT_EQUAL_UINT32(10, secondScheduleHintTicks);
//     TEST_ASSERT_EQUAL_UINT32(10, effect.lastReturnedScheduleHintTicks);
// }

// void test_effects_helper_relative_timing_matches_across_equal_tick_positions()
// {
//     const lumalink::render::EffectRenderingContext fineTickContext = makeTimingContext(250U, 250U, 1U);
//     const lumalink::render::EffectRenderingContext coarseTickContext = makeTimingContext(1250U, 50U, 5U);
//     const auto cycleRate = lumalink::effects::rateFromWholeUnits(1000);
//     const auto scrollRate = lumalink::effects::rateFromWholeUnits(256);

//     TEST_ASSERT_EQUAL_UINT16(lumalink::effects::computeTickCyclePhaseU16(fineTickContext, cycleRate),
//                              lumalink::effects::computeTickCyclePhaseU16(coarseTickContext, cycleRate));
//     TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(lumalink::effects::computeTickPalettePhaseIndex(
//                                  fineTickContext, scrollRate,
//                                  lumalink::effects::sanitizeUnitIntervalU16(0.25f))),
//                              static_cast<uint32_t>(lumalink::effects::computeTickPalettePhaseIndex(
//                                  coarseTickContext, scrollRate,
//                                  lumalink::effects::sanitizeUnitIntervalU16(0.25f))));
//     TEST_ASSERT_EQUAL_UINT16(
//         lumalink::effects::computeTickTravelBlendState(fineTickContext, cycleRate, false).seamPosition,
//         lumalink::effects::computeTickTravelBlendState(coarseTickContext, cycleRate, false).seamPosition);
//     TEST_ASSERT_EQUAL_UINT16(
//         lumalink::effects::computeTickTravelBlendState(fineTickContext, cycleRate, true).seamPosition,
//         lumalink::effects::computeTickTravelBlendState(coarseTickContext, cycleRate, true).seamPosition);
// }

// void test_effects_helper_tick_increment_model_consistent_across_rate_scale_pairs()
// {
//     const lumalink::render::EffectRenderingContext fastRateTiming = makeTimingContext(64U, 64U);
//     const lumalink::render::EffectRenderingContext slowRateTiming = makeTimingContext(128U, 128U);
//     const auto fastRate = lumalink::effects::rateFromWholeUnits(256);
//     const auto slowRate = lumalink::effects::rateFromWholeUnits(128);

//     TEST_ASSERT_EQUAL_UINT16(lumalink::effects::computeTickCyclePhaseU16(fastRateTiming, fastRate),
//                              lumalink::effects::computeTickCyclePhaseU16(slowRateTiming, slowRate));
//     TEST_ASSERT_EQUAL_UINT32(
//         static_cast<uint32_t>(lumalink::effects::computeTickPalettePhaseIndex(fastRateTiming, fastRate)),
//         static_cast<uint32_t>(lumalink::effects::computeTickPalettePhaseIndex(slowRateTiming, slowRate)));
//     TEST_ASSERT_EQUAL_UINT16(
//         lumalink::effects::computeTickTravelBlendState(fastRateTiming, fastRate, false).seamPosition,
//         lumalink::effects::computeTickTravelBlendState(slowRateTiming, slowRate, false).seamPosition);
// }

// void test_render_pipeline_pipeline_tick_index_increments_per_call()
// {
//     // pipelineTickIndex_ is incremented before the empty-outputs guard, so
//     // an otherwise empty pipeline is sufficient to verify increment behavior.
//     NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue;
//     OutputFactory outputFactory;
//     EffectManager effectManager;
//     PaletteCatalogStore paletteManager;
//     RenderPipeline pipeline(queue, outputFactory, effectManager, paletteManager);

//     for (uint32_t i = 0; i < 100; ++i)
//         (void)pipeline.loop();
//     TEST_ASSERT_EQUAL_UINT32(100U, lumalink::RenderPipelineTestAccess::pipelineTickIndex(pipeline));

//     for (uint32_t i = 0; i < 400; ++i)
//         (void)pipeline.loop();
//     TEST_ASSERT_EQUAL_UINT32(500U, lumalink::RenderPipelineTestAccess::pipelineTickIndex(pipeline));
// }

// void test_render_segment_state_mode_behaviors_preserved_under_tick_scheduling()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

//     // Off mode: pixels cleared on first call, nextEligibleFrameIndex stays 0
//     {
//         std::vector<lw::Color> storage(3, lw::Color{500, 0, 0, 0, 0});
//         std::array<lw::PixelView<lw::Color>::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

//         RenderSegmentState segment;
//         segment.segmentKey = "test";
//         segment.renderMode = SegmentRenderMode::Off;
//         segment.pixels = lw::PixelView<lw::Color>(std::span<lw::PixelView<lw::Color>::ChunkType>(chunks.data(), 1));

//         const auto result = segment.renderDueFrame(50);
//         TEST_ASSERT_FALSE(result.rendered);
//         TEST_ASSERT_TRUE(result.outputShowNeeded);
//         TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
//         TEST_ASSERT_TRUE(segment.offPixelsCleared);
//         TEST_ASSERT_TRUE(storage[0] == lw::Color{});

//         // Second call: already cleared, no work done
//         const auto result2 = segment.renderDueFrame(60);
//         TEST_ASSERT_FALSE(result2.rendered);
//         TEST_ASSERT_FALSE(result2.outputShowNeeded);
//         TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
//     }

//     // Missing palette: nextEligibleFrameIndex = tickIndex + 1 (one tick retry)
//     {
//         std::vector<lw::Color> storage(3);
//         std::array<lw::PixelView<lw::Color>::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

//         RenderSegmentState segment;
//         segment.segmentKey = "test";
//         segment.renderMode = SegmentRenderMode::Effect;
//         segment.effectStages.push_back(std::make_unique<CountingEffect>(10));
//         segment.pixels = lw::PixelView<lw::Color>(std::span<lw::PixelView<lw::Color>::ChunkType>(chunks.data(), 1));
//         // palette intentionally empty

//         const auto result = segment.renderDueFrame(70);
//         TEST_ASSERT_FALSE(result.rendered);
//         TEST_ASSERT_EQUAL_UINT32(71, segment.nextEligibleFrameIndex);
//     }

//     // External mode: no render, nextEligibleFrameIndex stays 0
//     {
//         std::vector<lw::Color> storage(3);
//         std::array<lw::PixelView<lw::Color>::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

//         RenderSegmentState segment;
//         segment.segmentKey = "test";
//         segment.renderMode = SegmentRenderMode::External;
//         segment.pixels = lw::PixelView<lw::Color>(std::span<lw::PixelView<lw::Color>::ChunkType>(chunks.data(), 1));

//         const auto result = segment.renderDueFrame(80);
//         TEST_ASSERT_FALSE(result.rendered);
//         TEST_ASSERT_FALSE(result.outputShowNeeded);
//         TEST_ASSERT_EQUAL_UINT32(0, segment.nextEligibleFrameIndex);
//     }
// }

// void test_configured_render_segment_state_diff_returns_empty_batch_for_equal_states()
// {
//     const ConfiguredRenderSegmentState start = makeConfiguredSegment("main", "aurora", "effects.demo");

//     const RenderCommandBatch commands = ConfiguredRenderSegmentStateDiff::diff(start, start);

//     TEST_ASSERT_TRUE(commands.empty());
// }

// void test_configured_render_segment_state_diff_emits_same_key_mutation_commands_in_runtime_order()
// {
//     ConfiguredRenderSegmentState start = makeConfiguredSegment("main", "aurora", "effects.original");
//     start.effectStages.push_back(makeEffectStage("effects.overlay.original"));

//     ConfiguredRenderSegmentState moveTo = start;
//     moveTo.enabled = false;
//     moveTo.renderMode = SegmentRenderMode::External;
//     moveTo.paletteSource = lumalink::makeFullRangeStopPaletteSource("112233", "445566");
//     moveTo.paletteParameters["speed"] = 42;
//     moveTo.effectStages = {makeEffectStage("effects.replacement"), makeEffectStage("effects.overlay.replacement")};

//     const RenderCommandBatch commands = ConfiguredRenderSegmentStateDiff::diff(start, moveTo);

//     TEST_ASSERT_EQUAL_UINT32(7, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEnabled),
//                             static_cast<uint8_t>(commands[0]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentRenderMode),
//                             static_cast<uint8_t>(commands[1]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentPalette),
//                             static_cast<uint8_t>(commands[2]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
//                             static_cast<uint8_t>(commands[3]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegmentEffectStage),
//                             static_cast<uint8_t>(commands[4]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[5]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::SetSegmentEffectStage),
//                             static_cast<uint8_t>(commands[6]->typeCode()));

//     const auto* enabledCommand = static_cast<const SetSegmentEnabledRenderCommand*>(commands[0].get());
//     const auto* renderModeCommand = static_cast<const SetSegmentRenderModeRenderCommand*>(commands[1].get());
//     const auto* deleteStageOneCommand = static_cast<const lumalink::DeleteSegmentEffectStageRenderCommand*>(commands[3].get());
//     const auto* deleteStageZeroCommand = static_cast<const lumalink::DeleteSegmentEffectStageRenderCommand*>(commands[4].get());
//     const auto* firstStageCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[5].get());
//     const auto* secondStageCommand = static_cast<const lumalink::SetSegmentEffectStageRenderCommand*>(commands[6].get());

//     TEST_ASSERT_EQUAL_STRING("main", enabledCommand->segmentKey.c_str());
//     TEST_ASSERT_FALSE(enabledCommand->enabled);
//     TEST_ASSERT_EQUAL_STRING("main", renderModeCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::External),
//                             static_cast<uint8_t>(renderModeCommand->renderMode));
//     TEST_ASSERT_EQUAL_STRING("main", deleteStageOneCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(1, deleteStageOneCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("main", deleteStageZeroCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_UINT32(0, deleteStageZeroCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.replacement", firstStageCommand->effectStage.requestedEffectId.c_str());
//     TEST_ASSERT_EQUAL_UINT32(0, firstStageCommand->stageIndex);
//     TEST_ASSERT_EQUAL_STRING("effects.overlay.replacement",
//                              secondStageCommand->effectStage.requestedEffectId.c_str());
//     TEST_ASSERT_EQUAL_UINT32(1, secondStageCommand->stageIndex);
// }

// void test_configured_render_segment_state_diff_replaces_segment_when_key_changes()
// {
//     const ConfiguredRenderSegmentState start = makeConfiguredSegment("main", "aurora", "effects.original");
//     const ConfiguredRenderSegmentState moveTo = makeConfiguredSegment("accent", "cycle", "effects.replacement");

//     const RenderCommandBatch commands = ConfiguredRenderSegmentStateDiff::diff(start, moveTo);

//     TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(commands.size()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::DeleteSegment),
//                             static_cast<uint8_t>(commands[0]->typeCode()));
//     TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderCommandType::AddSegment),
//                             static_cast<uint8_t>(commands[1]->typeCode()));

//     const auto* deleteCommand = static_cast<const DeleteSegmentRenderCommand*>(commands[0].get());
//     const auto* addCommand = static_cast<const AddSegmentRenderCommand*>(commands[1].get());
//     TEST_ASSERT_EQUAL_STRING("main", deleteCommand->segmentKey.c_str());
//     TEST_ASSERT_EQUAL_STRING("accent", addCommand->configuredSegment.segmentKey.c_str());
//     TEST_ASSERT_TRUE(addCommand->segmentDefinition == std::nullopt);
// }

// void test_render_segment_state_multi_stage_uses_single_shared_timing_context()
// {
//     HostFsFixture fixture;
//     writeDefaultCatalog(fixture);
//     ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
//     PaletteCatalogStore paletteManager;
//     TEST_ASSERT_TRUE(lumalink::test::beginPaletteCatalogWithBuiltIns(paletteManager));

//     std::vector<lw::Color> storage(2);
//     std::array<lw::PixelView<lw::Color>::ChunkType, 1> chunks{{{storage.data(), storage.size()}}};

//     auto stageAEffect = std::make_unique<LifecycleTrackingEffect>(1U);
//     auto stageBEffect = std::make_unique<LifecycleTrackingEffect>(4U);
//     LifecycleTrackingEffect* stageAPtr = stageAEffect.get();
//     LifecycleTrackingEffect* stageBPtr = stageBEffect.get();

//     RenderSegmentState segment;
//     segment.segmentKey = "test";
//     segment.renderMode = SegmentRenderMode::Effect;
//     segment.palette = buildResolvedPalette(paletteManager, "fallback");
//     segment.effectStages.push_back(std::move(stageAEffect));
//     segment.effectStages.push_back(std::move(stageBEffect));
//     segment.pixels = lw::PixelView<lw::Color>(std::span<lw::PixelView<lw::Color>::ChunkType>(chunks.data(), 1));

//     // Both stages receive the same render sequence, tick index, and tick delta.
//     const auto result = segment.renderDueFrame(0);
//     TEST_ASSERT_TRUE(result.rendered);
//     TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(0, stageAPtr->lastTickDelta);
//     TEST_ASSERT_EQUAL_UINT32(0, stageBPtr->lastTickDelta);

//     // Minimum schedule hint wins: the earliest stage requests the next tick.
//     TEST_ASSERT_EQUAL_UINT32(1U, segment.nextEligibleFrameIndex);

//     // Second render one tick later: both stages still share the same timing basis.
//     const auto result2 = segment.renderDueFrame(1);
//     TEST_ASSERT_TRUE(result2.rendered);
//     TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastRenderedRenderSequence);
//     TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastRenderedTickIndex);
//     TEST_ASSERT_EQUAL_UINT32(1, stageAPtr->lastTickDelta);
//     TEST_ASSERT_EQUAL_UINT32(1, stageBPtr->lastTickDelta);
// }

static int runUnitySuite()
{
    UNITY_BEGIN();
    // These test are currently disable as the render pipeline is undergoing significant changes and these tests are expected to be mostly or entirely invalidated. 
    // They will be re-enabled or replaced as appropriate once the new pipeline design is implemented. 
    // RUN_TEST(test_render_pipeline_renders_on_fixed_tick_schedule);
    // RUN_TEST(test_render_pipeline_renders_multiple_registered_segments_per_frame);
    // RUN_TEST(test_render_pipeline_keeps_rendering_when_output_is_busy);
    // RUN_TEST(test_render_pipeline_skips_rendering_for_disabled_segments);
    // RUN_TEST(test_render_pipeline_clears_pixels_when_segment_transitions_to_disabled);
    // RUN_TEST(test_render_pipeline_renders_again_after_segment_transitions_to_enabled);
    // RUN_TEST(test_render_pipeline_samples_selected_static_palette_through_default_effect);
    // RUN_TEST(test_render_pipeline_recreates_default_effect_when_segment_effect_is_reset);
    // RUN_TEST(test_render_pipeline_accepts_filter_only_effect_stage_sequences);
    // RUN_TEST(test_render_pipeline_switches_effect_instances_when_selection_changes);
    // RUN_TEST(test_render_pipeline_applies_overlay_after_base_effect);
    // RUN_TEST(test_render_pipeline_applies_overlay_phase_offset_fraction);
    // RUN_TEST(test_rendering_manager_publishes_related_segment_mutations_as_single_batch);
    // RUN_TEST(test_rendering_manager_begin_preserves_effect_parameters_when_normalization_fails);
    // RUN_TEST(test_rendering_manager_publishes_segment_enabled_mutation_as_render_command);
    // RUN_TEST(test_rendering_manager_set_segment_effect_stages_preserves_stage_order);
    // RUN_TEST(test_rendering_manager_publishes_overlay_mutations_as_segment_snapshots);
    // RUN_TEST(test_rendering_manager_emits_self_sufficient_runtime_mutation_commands);
    // RUN_TEST(test_configured_render_segment_state_diff_returns_empty_batch_for_equal_states);
    // RUN_TEST(test_configured_render_segment_state_diff_emits_same_key_mutation_commands_in_runtime_order);
    // RUN_TEST(test_configured_render_segment_state_diff_replaces_segment_when_key_changes);
    // RUN_TEST(test_render_pipeline_consumes_external_display_during_queue_drain);
    // RUN_TEST(test_render_pipeline_renders_output_backed_segment_after_explicit_activation);
    // RUN_TEST(test_render_pipeline_tracks_curated_segment_definition_transitions_without_state_repair);
    // RUN_TEST(test_render_pipeline_clears_pixels_when_standalone_segment_is_removed);
    // RUN_TEST(test_render_pipeline_clears_pixels_when_mapped_segment_definition_is_removed);
    // RUN_TEST(test_render_pipeline_concatenates_segment_runs_into_external_surface);
    // RUN_TEST(test_render_pipeline_rejects_overlapping_segment_runs);
    // RUN_TEST(test_render_pipeline_delete_stage_mutation_shifts_remaining_stages);
    // RUN_TEST(test_render_pipeline_applies_global_brightness_to_existing_and_new_outputs);
    // RUN_TEST(test_base_effect_keeps_timing_separate_from_runtime_state);
    // RUN_TEST(test_effects_helper_relative_timing_matches_across_equal_tick_positions);
    // RUN_TEST(test_effects_helper_tick_increment_model_consistent_across_rate_scale_pairs);
    // RUN_TEST(test_render_pipeline_pipeline_tick_index_increments_per_call);
    // RUN_TEST(test_render_segment_state_mode_behaviors_preserved_under_tick_scheduling);
    // RUN_TEST(test_render_segment_state_multi_stage_uses_single_shared_timing_context);
    return UNITY_END();
}

int run_test_a4_render_pipeline()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}

