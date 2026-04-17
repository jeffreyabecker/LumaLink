#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "ICreatePalettes.h"
#include "IFindEffectRegistrations.h"
#include "Logger.h"
#include "NativeThreadSafeQueue.h"
#include "render/OutputFactory.h"
#include "render/RenderCommand.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"
#include "RenderPipelineTestAccess.h"

namespace
{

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

struct OrchestrationFixture
{
    OrchestrationFixture()
        : queue(lumalink::RenderCommandQueueDepth), logger(), pipeline(queue, outputFactory, effectRegistry, paletteCreator, logger)
    {
    }

    lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue;
    lumalink::Logger logger;
    StubOutputFactory outputFactory;
    StubEffectRegistry effectRegistry;
    StubPaletteCreator paletteCreator;
    lumalink::RenderPipeline pipeline;
};

void test_render_pipeline_drains_queued_commands_in_batch_order_when_idle()
{
    OrchestrationFixture fixture;

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "seg";
    segment.enabled = true;
    segment.renderMode = lumalink::SegmentRenderMode::Effect;
    lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline)["seg"] = std::move(segment);

    lumalink::RenderCommandBatch batch;
    batch.push_back(std::make_unique<lumalink::SetSegmentEnabledRenderCommand>("seg", false));
    batch.push_back(std::make_unique<lumalink::SetSegmentEnabledRenderCommand>("seg", true));
    batch.push_back(
        std::make_unique<lumalink::SetSegmentRenderModeRenderCommand>("seg", lumalink::SegmentRenderMode::External));

    TEST_ASSERT_TRUE(fixture.queue.enqueue(std::move(batch)));

    TEST_ASSERT_FALSE(fixture.pipeline.loop());

    const auto& segments = lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline);
    const auto it = segments.find("seg");
    TEST_ASSERT_TRUE(it != segments.end());
    TEST_ASSERT_TRUE(it->second.enabled);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(lumalink::SegmentRenderMode::External),
                          static_cast<int>(it->second.renderMode));
}

void test_render_pipeline_applies_delete_segment_command_at_frame_boundary()
{
    OrchestrationFixture fixture;

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "seg";
    segment.enabled = true;
    lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline)["seg"] = std::move(segment);

    lumalink::RenderCommandBatch batch;
    batch.push_back(std::make_unique<lumalink::DeleteSegmentRenderCommand>("seg"));
    TEST_ASSERT_TRUE(fixture.queue.enqueue(std::move(batch)));

    TEST_ASSERT_FALSE(fixture.pipeline.loop());
    TEST_ASSERT_TRUE(lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline).empty());
}

void test_render_pipeline_drains_multiple_batches_in_fifo_order()
{
    OrchestrationFixture fixture;

    lumalink::RenderSegmentState segment;
    segment.segmentKey = "seg";
    segment.enabled = true;
    lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline)["seg"] = std::move(segment);

    lumalink::RenderCommandBatch first;
    first.push_back(std::make_unique<lumalink::SetSegmentEnabledRenderCommand>("seg", false));
    TEST_ASSERT_TRUE(fixture.queue.enqueue(std::move(first)));

    lumalink::RenderCommandBatch second;
    second.push_back(std::make_unique<lumalink::SetSegmentEnabledRenderCommand>("seg", true));
    TEST_ASSERT_TRUE(fixture.queue.enqueue(std::move(second)));

    TEST_ASSERT_FALSE(fixture.pipeline.loop());

    const auto& segments = lumalink::RenderPipelineTestAccess::runtimeSegments(fixture.pipeline);
    const auto it = segments.find("seg");
    TEST_ASSERT_TRUE(it != segments.end());
    TEST_ASSERT_TRUE(it->second.enabled);
    TEST_ASSERT_EQUAL_UINT32(1U, lumalink::RenderPipelineTestAccess::pipelineTickIndex(fixture.pipeline));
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
    RUN_TEST(test_render_pipeline_drains_queued_commands_in_batch_order_when_idle);
    RUN_TEST(test_render_pipeline_applies_delete_segment_command_at_frame_boundary);
    RUN_TEST(test_render_pipeline_drains_multiple_batches_in_fifo_order);
    return UNITY_END();
}

} // namespace

int run_test_a4_render_pipeline_orchestration()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
