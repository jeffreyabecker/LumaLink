#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <memory>
#include <string>

#include "App.h"
#include "HostFsFixture.h"
#include "Logger.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneTypes.h"
#include <lumalink/platform/TransportFactory.h>
#include "IRuntime.h"
#include "NativeThreadSafeQueue.h"
#include "test/support/include/OutputTestBuilders.h"

using lumalink::App;
using lumalink::ConfiguredRenderSegmentState;
using lumalink::Logger;
using lumalink::RuntimeControlSnapshot;
using lumalink::SceneAbstractParameterDescriptor;
using lumalink::SceneApplyMutationOutcome;
using lumalink::SceneApplyRequest;
using lumalink::SceneDefinitionRecord;
using lumalink::SceneExpressionValue;
using lumalink::SceneReferenceValue;
using lumalink::SceneScalarValue;
using lumalink::SceneStageParameter;
using lumalink::SceneStageRecord;
using lumalink::SegmentDefinitionConfig;
using lumalink::SegmentRunConfig;
using lumalink::test::HostFsFixture;
using lumalink::test::StripOutputOptions;

namespace
{

// class RuntimeStub final : public lumalink::IRuntime
// {
//   public:
//     bool start(lumalink::KernelTaskRegistration&) override { return true; }
//     TickCount currentTickCount() const override { return 0; }
//     TickCount millisecondsToTicks(uint32_t milliseconds) const override { return milliseconds; }
//     void delay(TickCount) const override {}
//     void yield() const override {}
//     void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override { lastWakeTime += periodTicks; }
//     void requestStop() override {}
//     void join() override {}
//      RuntimeControlSnapshot getRuntimeControlSnapshot() const override { return snapshot_; }
//     bool requestOrderlyShutdown() override { return true; }
//     bool requestReboot() override { return true; }
//     std::unique_ptr<lumalink::ThreadSafeQueue<lumalink::RenderCommandBatch>> createRenderCommandQueue() override
//     {
//         return std::make_unique<lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch>>(
//             lumalink::RenderCommandQueueDepth);
//     }

//     RuntimeControlSnapshot snapshot_{};
// };

// class SceneApplicationFixture
// {
//   public:
//     SceneApplicationFixture()
//                 : logger_(),
//                     services_([this]()
//                                         {
//                         lumalink::ServiceRegistry services;
//                         services.set(lumalink::service_tags::FileSystem, hostFs_.filesystem());
//                         services.set(lumalink::service_tags::Runtime,
//                                                                          static_cast<lumalink::IRuntime*>(&runtime_));
//                         services.set(lumalink::service_tags::NetworkTransportFactory,
//                                  static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
//                         services.set<uint16_t>(lumalink::service_tags::HttpListenPort, httpListenPort_);
//                                                 return services;
//                                         }()),
//                     app_(AppDependencies{.logger = logger_, .services = services_, .configPath = hostFs_.configRoot().c_str()})
//     {
//         logger_.setSink(lumalink::nilLogSink);
//         runtime_.snapshot_.millisecondsPerTick = 25;
//     }

//     void setUp()
//     {
//         TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
//         app_.setUp();

//         TEST_ASSERT_TRUE(app_.renderingManager().addOutput(lumalink::test::makeStripOutputDefinition(StripOutputOptions{
//             .key = "main",
//             .type = "debug-only",
//             .length = 8,
//             .pin = 2,
//             .colorOrder = "GRB",
//             .protocolColorModel = "rgb",
//             .frequencyKHz = 800,
//         })));

//         SegmentDefinitionConfig definition;
//         definition.key = "main";
//         definition.title = "Main";
//         definition.runs.push_back(SegmentRunConfig{.outputKey = "main", .physicalStart = 0, .physicalLength = 8});
//         TEST_ASSERT_TRUE(app_.renderingManager().addSegmentDefinition(std::move(definition)));
//     }

//      SceneDefinitionRecord makeScene(const std::string_view id) const
//     {
//         SceneDefinitionRecord record;
//         record.id = std::string(id);
//         record.displayName = "Temporal Rainbow Breath";
//         record.description = "Demo";
//         record.tags = {"ambient"};

//         SceneAbstractParameterDescriptor speed;
//         speed.id = "speed";
//         speed.displayName = "Speed";
//         speed.type = lumalink::SceneAbstractParameterType::Slider;
//         speed.minValue = 1;
//         speed.maxValue = 10;
//         speed.defaultValue = 5;
//         record.abstractParameters.push_back(std::move(speed));

//         SceneAbstractParameterDescriptor waveform;
//         waveform.id = "waveform";
//         waveform.displayName = "Waveform";
//         waveform.type = lumalink::SceneAbstractParameterType::Lookup;
//         waveform.builtInType = std::string("waveform");
//         waveform.defaultChoice = 0U;
//         record.abstractParameters.push_back(std::move(waveform));

//         SceneStageRecord stage0;
//         stage0.stageIndex = 0;
//         stage0.effectId = "colorloop";
//         stage0.parameters.push_back(SceneStageParameter{"scale_palette", SceneScalarValue{false}});
//         stage0.parameters.push_back(SceneStageParameter{"phase_rate", SceneExpressionValue{"speed * -3800 + 42000"}});
//         record.stages.push_back(std::move(stage0));

//         SceneStageRecord stage1;
//         stage1.stageIndex = 1;
//         stage1.effectId = "intensity_in_time";
//         stage1.parameters.push_back(SceneStageParameter{"waveform", SceneReferenceValue{"waveform"}});
//         stage1.parameters.push_back(SceneStageParameter{"cycle_rate", SceneExpressionValue{"6000 / ms_per_tick"}});
//         record.stages.push_back(std::move(stage1));

//         return record;
//     }

//     Logger logger_;
//     HostFsFixture hostFs_;
//     lumalink::platform::TransportFactory transportFactory_{};
//     uint16_t httpListenPort_ = 80;
//     lumalink::ServiceRegistry services_{};
//     RuntimeStub runtime_{};
//     App app_;
// };

// std::unique_ptr<SceneApplicationFixture> ActiveFixture;

//  const ConfiguredRenderSegmentState* findSegment(App& app, const std::string_view segmentKey)
// {
//     for (const ConfiguredRenderSegmentState& segment : app.renderingManager().configuredSegments())
//     {
//         if (segment.segmentKey == segmentKey)
//         {
//             return &segment;
//         }
//     }

//     return nullptr;
// }

static void localSetUp()
{
    // ActiveFixture = std::make_unique<SceneApplicationFixture>();
    // ActiveFixture->setUp();
}

static void localTearDown()
{
    //ActiveFixture.reset();
}

// void test_scene_application_service_applies_scene_to_existing_segment_and_preserves_palette()
// {
//     TEST_ASSERT_TRUE(ActiveFixture->app_.renderingManager().upsertSegment(
//         lumalink::ConfiguredRenderSegmentState{.segmentKey = "main", .paletteSource = "lw.rainbow"}));
//     TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

//     SceneApplyRequest request;
//     request.sceneId = "temporal-rainbow-breath";
//     request.segmentKeys = {"main"};
//     request.abstractParameters = {{"speed", int32_t{3}}, {"waveform", std::string("triangle")}};

//     const auto result = ActiveFixture->app_.sceneApplicationService().applyScene(request);
//     TEST_ASSERT_EQUAL_INT(static_cast<int>(SceneApplyMutationOutcome::Applied), static_cast<int>(result.outcome));

//     const ConfiguredRenderSegmentState* segment = findSegment(ActiveFixture->app_, "main");
//     TEST_ASSERT_NOT_NULL(segment);
//     TEST_ASSERT_EQUAL_INT(static_cast<int>(lumalink::SegmentRenderMode::Effect), static_cast<int>(segment->renderMode));
//     TEST_ASSERT_EQUAL_STRING("lw.rainbow", segment->paletteSource.c_str());
//     TEST_ASSERT_EQUAL_UINT32(2, segment->effectStages.size());
//     TEST_ASSERT_EQUAL_STRING("colorloop", segment->effectStages[0].requestedEffectId.c_str());
//     TEST_ASSERT_EQUAL_STRING("intensity_in_time", segment->effectStages[1].requestedEffectId.c_str());
// }

// void test_scene_application_service_auto_activates_missing_segment_state()
// {
//     TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

//     SceneApplyRequest request;
//     request.sceneId = "temporal-rainbow-breath";
//     request.segmentKeys = {"main"};

//     const auto result = ActiveFixture->app_.sceneApplicationService().applyScene(request);
//     TEST_ASSERT_EQUAL_INT(static_cast<int>(SceneApplyMutationOutcome::Applied), static_cast<int>(result.outcome));

//     const ConfiguredRenderSegmentState* segment = findSegment(ActiveFixture->app_, "main");
//     TEST_ASSERT_NOT_NULL(segment);
//     TEST_ASSERT_TRUE(segment->enabled);
//     TEST_ASSERT_EQUAL_UINT32(2, segment->effectStages.size());
// }

// void test_scene_application_service_rejects_invalid_requests_and_reports_nochange()
// {
//     TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

//     SceneApplyRequest missingScene;
//     missingScene.sceneId = "missing";
//     missingScene.segmentKeys = {"main"};
//     TEST_ASSERT_EQUAL_INT(
//         static_cast<int>(SceneApplyMutationOutcome::NotFound),
//         static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(missingScene).outcome));

//     SceneApplyRequest invalidLookup;
//     invalidLookup.sceneId = "temporal-rainbow-breath";
//     invalidLookup.segmentKeys = {"main"};
//     invalidLookup.abstractParameters = {{"waveform", std::string("unknown")}};
//     TEST_ASSERT_EQUAL_INT(
//         static_cast<int>(SceneApplyMutationOutcome::InvalidRequest),
//         static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(invalidLookup).outcome));

//     SceneApplyRequest applyRequest;
//     applyRequest.sceneId = "temporal-rainbow-breath";
//     applyRequest.segmentKeys = {"main"};
//     TEST_ASSERT_EQUAL_INT(
//         static_cast<int>(SceneApplyMutationOutcome::Applied),
//         static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(applyRequest).outcome));
//     TEST_ASSERT_EQUAL_INT(
//         static_cast<int>(SceneApplyMutationOutcome::NoChange),
//         static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(applyRequest).outcome));
// }

static int runUnitySuite()
{
    UNITY_BEGIN();
    // RUN_TEST(test_scene_application_service_applies_scene_to_existing_segment_and_preserves_palette);
    // RUN_TEST(test_scene_application_service_auto_activates_missing_segment_state);
    // RUN_TEST(test_scene_application_service_rejects_invalid_requests_and_reports_nochange);
    return UNITY_END();
}

} // namespace

int run_test_a5_scene_application()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}