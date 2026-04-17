#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "ICreatePalettes.h"
#include "IFindEffectRegistrations.h"
#include "Logger.h"
#include "render/OutputFactory.h"
#include "render/RenderCommand.h"
#include "render/RenderPipelineDependencies.h"
#include "render/RenderPipelineState.h"

namespace
{

class FakePixelBus final : public lw::IPixelBus<lw::Color>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override { ++showCount_; }

    bool isReadyToUpdate() const override { return ready_; }

    void setBrightness(const BrightnessType brightness) override { brightness_ = brightness; }

    BrightnessType brightness() const override { return brightness_; }

    lw::PixelView<lw::Color>& pixels() override { return view_; }

    const lw::PixelView<lw::Color>& pixels() const override { return view_; }

    uint32_t showCount() const { return showCount_; }

  private:
    lw::PixelView<lw::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    std::span<lw::PixelView<lw::Color>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<lw::Color> pixels_{};
    std::vector<lw::PixelView<lw::Color>::ChunkType> chunks_{};
    lw::PixelView<lw::Color> view_{};
    BrightnessType brightness_ = std::numeric_limits<BrightnessType>::max();
    bool ready_ = true;
    uint32_t showCount_ = 0;
};

class StubOutputFactory final : public lumalink::ICreateOutputBusses
{
  public:
    std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(const lumalink::OutputDefinition&) const override
    {
        return nullptr;
    }
};

class StubEffectRegistry final : public lumalink::IFindEffectRegistrations
{
  public:
    const lumalink::render::EffectRegistration* find(std::string_view) const override
    {
        return &registration_;
    }

  private:
    lumalink::render::EffectRegistration registration_{
        .id = "stub.effect",
        .displayName = "Stub Effect",
        .sourceModule = "test",
        .description = "test effect",
        .stageKind = lumalink::render::EffectStageKind::Source,
        .getJsonSchema = []() -> JsonDocument { return lumalink::render::makeEmptyEffectParameterSchema(); },
        .validateParameters = lumalink::render::makeObjectParameterValidator(),
        .factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<lumalink::render::NilEffect>(); },
    };
};

class StubPaletteCreator final : public lumalink::ICreatePalettes
{
  public:
    lumalink::RuntimePaletteHandle createPalette(std::string_view) const override
    {
        return lumalink::RuntimePalette::parseDynamic("0,000000|255,FFFFFF");
    }
};

struct CommandFixture
{
    CommandFixture()
        : logger(), dependencies{outputFactory, effectRegistry, paletteCreator, logger}
    {
    }

    lumalink::Logger logger{};
    StubOutputFactory outputFactory{};
    StubEffectRegistry effectRegistry{};
    StubPaletteCreator paletteCreator{};
    lumalink::RenderPipelineDependencies dependencies;
    lumalink::RenderPipelineState state{};
};

lw::Color makeColor(const uint16_t value)
{
    return lw::Color{value, value, value, 0, 0};
}

void test_set_global_brightness_updates_all_outputs_and_pending_show()
{
    CommandFixture fixture;
    fixture.state.outputs_["main"].bus = std::make_unique<FakePixelBus>(6);
    fixture.state.outputs_["accent"].bus = std::make_unique<FakePixelBus>(4);

    const lumalink::SetGlobalBrightnessRenderCommand command(64);
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    TEST_ASSERT_EQUAL_UINT32(64, fixture.state.globalBrightness_);
    TEST_ASSERT_TRUE(fixture.state.pendingOutputShow_);

    const auto* mainBus = static_cast<FakePixelBus*>(fixture.state.outputs_["main"].bus.get());
    const auto* accentBus = static_cast<FakePixelBus*>(fixture.state.outputs_["accent"].bus.get());
    TEST_ASSERT_NOT_NULL(mainBus);
    TEST_ASSERT_NOT_NULL(accentBus);
    TEST_ASSERT_EQUAL_UINT32(64, mainBus->brightness());
    TEST_ASSERT_EQUAL_UINT32(64, accentBus->brightness());
}

void test_set_segment_display_external_segment_copies_and_zero_fills()
{
    CommandFixture fixture;
    fixture.state.outputs_["main"].bus = std::make_unique<FakePixelBus>(3);

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "main";
    segment.enabled = true;
    segment.renderMode = lumalink::SegmentRenderMode::External;
    segment.pixels = fixture.state.outputs_["main"].bus->pixels();
    segment.offPixelsCleared = true;
    fixture.state.runtimeSegments_["main"] = std::move(segment);

    const lumalink::SetSegmentDisplayRenderCommand command(
        "main", std::vector<lw::Color>{makeColor(101), makeColor(202)});
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    const auto runtimeSegmentIt = fixture.state.runtimeSegments_.find("main");
    TEST_ASSERT_TRUE(runtimeSegmentIt != fixture.state.runtimeSegments_.end());
    const lumalink::RenderSegmentState& runtimeSegment = runtimeSegmentIt->second;
    TEST_ASSERT_EQUAL_UINT32(3, runtimeSegment.pixels.size());
    TEST_ASSERT_EQUAL_UINT32(101, runtimeSegment.pixels[0]['R']);
    TEST_ASSERT_EQUAL_UINT32(202, runtimeSegment.pixels[1]['R']);
    TEST_ASSERT_EQUAL_UINT32(0, runtimeSegment.pixels[2]['R']);
    TEST_ASSERT_FALSE(runtimeSegment.offPixelsCleared);
    TEST_ASSERT_TRUE(fixture.state.pendingOutputShow_);
}

void test_set_segment_display_ignores_disabled_or_non_external_segments()
{
    CommandFixture fixture;
    fixture.state.outputs_["main"].bus = std::make_unique<FakePixelBus>(2);

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "main";
    segment.enabled = false;
    segment.renderMode = lumalink::SegmentRenderMode::External;
    segment.pixels = fixture.state.outputs_["main"].bus->pixels();
    segment.pixels[0] = makeColor(11);
    segment.pixels[1] = makeColor(22);
    fixture.state.runtimeSegments_["main"] = std::move(segment);

    const lumalink::SetSegmentDisplayRenderCommand command(
        "main", std::vector<lw::Color>{makeColor(33), makeColor(44)});
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    const auto runtimeSegmentIt = fixture.state.runtimeSegments_.find("main");
    TEST_ASSERT_TRUE(runtimeSegmentIt != fixture.state.runtimeSegments_.end());
    const lumalink::RenderSegmentState& runtimeSegment = runtimeSegmentIt->second;
    TEST_ASSERT_EQUAL_UINT32(11, runtimeSegment.pixels[0]['R']);
    TEST_ASSERT_EQUAL_UINT32(22, runtimeSegment.pixels[1]['R']);
    TEST_ASSERT_FALSE(fixture.state.pendingOutputShow_);
}

void test_set_segment_effect_stage_sparse_index_grows_with_null_gaps()
{
    CommandFixture fixture;

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "seg";
    segment.renderedFrames = 7;
    segment.nextEligibleFrameIndex = 9;
    segment.offPixelsCleared = true;
    fixture.state.runtimeSegments_["seg"] = std::move(segment);

    const lumalink::SetSegmentEffectStageRenderCommand command(
        "seg", 3, lumalink::makeConfiguredRenderEffectStage("stub.effect"));
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    const auto runtimeSegmentIt = fixture.state.runtimeSegments_.find("seg");
    TEST_ASSERT_TRUE(runtimeSegmentIt != fixture.state.runtimeSegments_.end());
    const lumalink::RenderSegmentState& runtimeSegment = runtimeSegmentIt->second;
    TEST_ASSERT_EQUAL_UINT32(4, runtimeSegment.effectStages.size());
    TEST_ASSERT_NULL(runtimeSegment.effectStages[0].get());
    TEST_ASSERT_NULL(runtimeSegment.effectStages[1].get());
    TEST_ASSERT_NULL(runtimeSegment.effectStages[2].get());
    TEST_ASSERT_NOT_NULL(runtimeSegment.effectStages[3].get());
    TEST_ASSERT_EQUAL_UINT32(0, runtimeSegment.renderedFrames);
    TEST_ASSERT_EQUAL_UINT32(0, runtimeSegment.nextEligibleFrameIndex);
    TEST_ASSERT_FALSE(runtimeSegment.offPixelsCleared);
}

void test_delete_segment_effect_stage_compacts_stage_vector()
{
    CommandFixture fixture;

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "seg";
    segment.effectStages.push_back(std::make_unique<lumalink::render::NilEffect>());
    segment.effectStages.push_back(std::make_unique<lumalink::render::NilEffect>());
    segment.effectStages.push_back(std::make_unique<lumalink::render::NilEffect>());
    fixture.state.runtimeSegments_["seg"] = std::move(segment);

    const lumalink::DeleteSegmentEffectStageRenderCommand command("seg", 1);
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    const auto runtimeSegmentIt = fixture.state.runtimeSegments_.find("seg");
    TEST_ASSERT_TRUE(runtimeSegmentIt != fixture.state.runtimeSegments_.end());
    const lumalink::RenderSegmentState& runtimeSegment = runtimeSegmentIt->second;
    TEST_ASSERT_EQUAL_UINT32(2, runtimeSegment.effectStages.size());
    TEST_ASSERT_NOT_NULL(runtimeSegment.effectStages[0].get());
    TEST_ASSERT_NOT_NULL(runtimeSegment.effectStages[1].get());
}

void test_delete_output_removes_dependent_segments()
{
    CommandFixture fixture;
    fixture.state.outputs_["main"].bus = std::make_unique<FakePixelBus>(5);
    fixture.state.outputs_["accent"].bus = std::make_unique<FakePixelBus>(3);

    lumalink::RenderSegmentState mainSegment;
    mainSegment.segmentKey = "main-segment";
    mainSegment.outputKeys.push_back("main");
    fixture.state.runtimeSegments_["main-segment"] = std::move(mainSegment);

    lumalink::RenderSegmentState accentSegment;
    accentSegment.segmentKey = "accent-segment";
    accentSegment.outputKeys.push_back("accent");
    fixture.state.runtimeSegments_["accent-segment"] = std::move(accentSegment);

    const lumalink::DeleteOutputRenderCommand command("main");
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    TEST_ASSERT_TRUE(fixture.state.outputs_.find("main") == fixture.state.outputs_.end());
    TEST_ASSERT_TRUE(fixture.state.runtimeSegments_.find("main-segment") == fixture.state.runtimeSegments_.end());
    TEST_ASSERT_TRUE(fixture.state.runtimeSegments_.find("accent-segment") != fixture.state.runtimeSegments_.end());
}

void test_add_segment_rejects_unknown_output_reference()
{
    CommandFixture fixture;

    lumalink::ConfiguredRenderSegmentState configured;
    configured.segmentKey = "seg";
    configured.paletteSource = "0,000000|255,FFFFFF";
    configured.effectStages.push_back(lumalink::makeConfiguredRenderEffectStage("stub.effect"));

    lumalink::SegmentDefinitionConfig definition;
    definition.key = "seg";
    definition.runs.push_back(
        lumalink::SegmentRunConfig{.outputKey = "missing", .physicalStart = 0, .physicalLength = 2});

    const lumalink::AddSegmentRenderCommand command(configured, definition);
    TEST_ASSERT_FALSE(command.applyTo(fixture.state, fixture.dependencies));
    TEST_ASSERT_TRUE(fixture.state.runtimeSegments_.find("seg") == fixture.state.runtimeSegments_.end());
}

void test_add_segment_binds_mapped_runs_into_concatenated_pixel_view()
{
    CommandFixture fixture;
    fixture.state.outputs_["main"].bus = std::make_unique<FakePixelBus>(3);
    fixture.state.outputs_["aux"].bus = std::make_unique<FakePixelBus>(2);

    lumalink::ConfiguredRenderSegmentState configured;
    configured.segmentKey = "seg";
    configured.paletteSource = "0,000000|255,FFFFFF";
    configured.effectStages.push_back(lumalink::makeConfiguredRenderEffectStage("stub.effect"));

    lumalink::SegmentDefinitionConfig definition;
    definition.key = "seg";
    definition.runs.push_back(
        lumalink::SegmentRunConfig{.outputKey = "main", .physicalStart = 0, .physicalLength = 3});
    definition.runs.push_back(
        lumalink::SegmentRunConfig{.outputKey = "aux", .physicalStart = 0, .physicalLength = 2});

    const lumalink::AddSegmentRenderCommand command(configured, definition);
    TEST_ASSERT_TRUE(command.applyTo(fixture.state, fixture.dependencies));

    const auto runtimeSegmentIt = fixture.state.runtimeSegments_.find("seg");
    TEST_ASSERT_TRUE(runtimeSegmentIt != fixture.state.runtimeSegments_.end());
    const lumalink::RenderSegmentState& runtimeSegment = runtimeSegmentIt->second;
    TEST_ASSERT_EQUAL_UINT32(2, runtimeSegment.outputKeys.size());
    TEST_ASSERT_TRUE(runtimeSegment.outputKeys[0] == "main");
    TEST_ASSERT_TRUE(runtimeSegment.outputKeys[1] == "aux");
    TEST_ASSERT_EQUAL_UINT32(5, runtimeSegment.pixels.size());
}

static void localSetUp()
{
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_set_global_brightness_updates_all_outputs_and_pending_show);
    RUN_TEST(test_set_segment_display_external_segment_copies_and_zero_fills);
    RUN_TEST(test_set_segment_display_ignores_disabled_or_non_external_segments);
    RUN_TEST(test_set_segment_effect_stage_sparse_index_grows_with_null_gaps);
    RUN_TEST(test_delete_segment_effect_stage_compacts_stage_vector);
    RUN_TEST(test_delete_output_removes_dependent_segments);
    RUN_TEST(test_add_segment_rejects_unknown_output_reference);
    RUN_TEST(test_add_segment_binds_mapped_runs_into_concatenated_pixel_view);
    return UNITY_END();
}

} // namespace

int run_test_a4_render_command_apply()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}