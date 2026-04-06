#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <memory>
#include <string>

#include "App.h"
#include "HostFsFixture.h"
#include "observability/Logger.h"
#include "platform/native/NativeTaskRuntime.h"
#include "test/support/include/OutputTestBuilders.h"

using PicoLED::App;
using PicoLED::AppDependencies;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::Logger;
using PicoLED::RuntimeControlSnapshot;
using PicoLED::SceneAbstractParameterDescriptor;
using PicoLED::SceneAbstractParameterInput;
using PicoLED::SceneApplyMutationOutcome;
using PicoLED::SceneApplyRequest;
using PicoLED::SceneDefinitionRecord;
using PicoLED::SceneExpressionValue;
using PicoLED::SceneReferenceValue;
using PicoLED::SceneScalarValue;
using PicoLED::SceneStageParameter;
using PicoLED::SceneStageRecord;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::Test::HostFsFixture;
using PicoLED::Test::StripOutputOptions;

namespace
{

class RuntimeControlStub : public PicoLED::IRuntimeControlSurface
{
  public:
    [[nodiscard]] RuntimeControlSnapshot getRuntimeControlSnapshot() const override { return snapshot_; }
    bool requestOrderlyShutdown() override { return true; }
    bool requestReboot() override { return true; }

    RuntimeControlSnapshot snapshot_{};
};

class SceneApplicationFixture
{
  public:
    SceneApplicationFixture()
        : logger_(), app_(AppDependencies{.logger = logger_,
                                          .filesystem = hostFs_.filesystem(),
                                          .configPath = hostFs_.configRoot().c_str(),
                                          .taskRuntime = &taskRuntime_,
                                          .runtimeControl = &runtimeControl_})
    {
        logger_.setSink(PicoLED::nilLogSink);
        runtimeControl_.snapshot_.millisecondsPerTick = 25;
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();

        TEST_ASSERT_TRUE(app_.renderingManager().addOutput(PicoLED::Test::makeStripOutputDefinition(StripOutputOptions{
            .key = "main",
            .type = "debug-only",
            .length = 8,
            .pin = 2,
            .colorOrder = "GRB",
            .protocolColorModel = "rgb",
            .frequencyKHz = 800,
        })));

        SegmentDefinitionConfig definition;
        definition.key = "main";
        definition.title = "Main";
        definition.runs.push_back(SegmentRunConfig{.outputKey = "main", .physicalStart = 0, .physicalLength = 8});
        TEST_ASSERT_TRUE(app_.renderingManager().addSegmentDefinition(std::move(definition)));
    }

    [[nodiscard]] SceneDefinitionRecord makeScene(const std::string_view id) const
    {
        SceneDefinitionRecord record;
        record.id = std::string(id);
        record.displayName = "Temporal Rainbow Breath";
        record.description = "Demo";
        record.tags = {"ambient"};
        record.version = 1;

        SceneAbstractParameterDescriptor speed;
        speed.id = "speed";
        speed.displayName = "Speed";
        speed.type = PicoLED::SceneAbstractParameterType::Slider;
        speed.minValue = 1;
        speed.maxValue = 10;
        speed.defaultValue = 5;
        record.abstractParameters.push_back(std::move(speed));

        SceneAbstractParameterDescriptor waveform;
        waveform.id = "waveform";
        waveform.displayName = "Waveform";
        waveform.type = PicoLED::SceneAbstractParameterType::Lookup;
        waveform.builtInType = std::string("waveform");
        waveform.defaultChoice = 0U;
        record.abstractParameters.push_back(std::move(waveform));

        SceneStageRecord stage0;
        stage0.stageIndex = 0;
        stage0.effectId = "colorloop";
        stage0.parameters.push_back(SceneStageParameter{"scale_palette", SceneScalarValue{false}});
        stage0.parameters.push_back(SceneStageParameter{"phase_rate", SceneExpressionValue{"speed * -3800 + 42000"}});
        record.stages.push_back(std::move(stage0));

        SceneStageRecord stage1;
        stage1.stageIndex = 1;
        stage1.effectId = "intensity_in_time";
        stage1.parameters.push_back(SceneStageParameter{"waveform", SceneReferenceValue{"waveform"}});
        stage1.parameters.push_back(SceneStageParameter{"cycle_rate", SceneExpressionValue{"6000 / ms_per_tick"}});
        record.stages.push_back(std::move(stage1));

        return record;
    }

    Logger logger_;
    HostFsFixture hostFs_;
    PicoLED::NativeTaskRuntime taskRuntime_{};
    RuntimeControlStub runtimeControl_{};
    App app_;
};

std::unique_ptr<SceneApplicationFixture> ActiveFixture;

[[nodiscard]] const ConfiguredRenderSegmentState* findSegment(App& app, const std::string_view segmentKey)
{
    for (const ConfiguredRenderSegmentState& segment : app.renderingManager().configuredSegments())
    {
        if (segment.segmentKey == segmentKey)
        {
            return &segment;
        }
    }

    return nullptr;
}

static void localSetUp()
{
    ActiveFixture = std::make_unique<SceneApplicationFixture>();
    ActiveFixture->setUp();
}

static void localTearDown()
{
    ActiveFixture.reset();
}

void test_scene_application_service_applies_scene_to_existing_segment_and_preserves_palette()
{
    TEST_ASSERT_TRUE(ActiveFixture->app_.renderingManager().stageSegment(
        PicoLED::ConfiguredRenderSegmentState{.segmentKey = "main"}));
    TEST_ASSERT_TRUE(ActiveFixture->app_.renderingManager().stageSegmentPalette("main", "lw.rainbow", {}));
    TEST_ASSERT_TRUE(ActiveFixture->app_.renderingManager().applyStagedSegments());
    TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    SceneApplyRequest request;
    request.sceneId = "temporal-rainbow-breath";
    request.segmentKeys = {"main"};
    request.abstractParameters = {{"speed", int32_t{3}}, {"waveform", std::string("triangle")}};

    const auto result = ActiveFixture->app_.sceneApplicationService().applyScene(request);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SceneApplyMutationOutcome::Applied), static_cast<int>(result.outcome));

    const ConfiguredRenderSegmentState* segment = findSegment(ActiveFixture->app_, "main");
    TEST_ASSERT_NOT_NULL(segment);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PicoLED::SegmentRenderMode::Effect), static_cast<int>(segment->renderMode));
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", segment->paletteSource.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, segment->effectStages.size());
    TEST_ASSERT_EQUAL_STRING("colorloop", segment->effectStages[0].requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("intensity_in_time", segment->effectStages[1].requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_INT(30600, std::get<int32_t>(segment->effectStages[0].parameterValues[1].value));
    TEST_ASSERT_EQUAL_STRING("triangle",
                             std::get<std::string>(segment->effectStages[1].parameterValues[0].value).c_str());
    TEST_ASSERT_EQUAL_INT(240, std::get<int32_t>(segment->effectStages[1].parameterValues[1].value));
}

void test_scene_application_service_auto_activates_missing_segment_state()
{
    TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    SceneApplyRequest request;
    request.sceneId = "temporal-rainbow-breath";
    request.segmentKeys = {"main"};

    const auto result = ActiveFixture->app_.sceneApplicationService().applyScene(request);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SceneApplyMutationOutcome::Applied), static_cast<int>(result.outcome));

    const ConfiguredRenderSegmentState* segment = findSegment(ActiveFixture->app_, "main");
    TEST_ASSERT_NOT_NULL(segment);
    TEST_ASSERT_TRUE(segment->enabled);
    TEST_ASSERT_EQUAL_UINT32(2, segment->effectStages.size());
}

void test_scene_application_service_rejects_invalid_requests_and_reports_nochange()
{
    TEST_ASSERT_TRUE(ActiveFixture->app_.scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    SceneApplyRequest missingScene;
    missingScene.sceneId = "missing";
    missingScene.segmentKeys = {"main"};
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(SceneApplyMutationOutcome::NotFound),
        static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(missingScene).outcome));

    SceneApplyRequest invalidLookup;
    invalidLookup.sceneId = "temporal-rainbow-breath";
    invalidLookup.segmentKeys = {"main"};
    invalidLookup.abstractParameters = {{"waveform", std::string("unknown")}};
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(SceneApplyMutationOutcome::InvalidRequest),
        static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(invalidLookup).outcome));

    SceneApplyRequest applyRequest;
    applyRequest.sceneId = "temporal-rainbow-breath";
    applyRequest.segmentKeys = {"main"};
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(SceneApplyMutationOutcome::Applied),
        static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(applyRequest).outcome));
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(SceneApplyMutationOutcome::NoChange),
        static_cast<int>(ActiveFixture->app_.sceneApplicationService().applyScene(applyRequest).outcome));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_application_service_applies_scene_to_existing_segment_and_preserves_palette);
    RUN_TEST(test_scene_application_service_auto_activates_missing_segment_state);
    RUN_TEST(test_scene_application_service_rejects_invalid_requests_and_reports_nochange);
    return UNITY_END();
}

} // namespace

int run_test_a5_scene_application()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}