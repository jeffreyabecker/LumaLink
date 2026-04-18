#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <cstdint>
#include <limits>
#include <memory>

#include "PixelSurface.h"
#include "render/RenderSegmentState.h"

namespace
{

class ScheduledTestEffect final : public lumalink::render::BaseEffect
{
  public:
    explicit ScheduledTestEffect(const uint32_t scheduleHintTicks) : scheduleHintTicks_(scheduleHintTicks)
    {
    }

    uint32_t typeCode() const override { return 1U; }

    uint32_t computeScheduleHint(const lumalink::render::EffectRenderingContext&) const override
    {
        return scheduleHintTicks_;
    }

    uint32_t renderCount() const { return renderCount_; }
    uint32_t lastTickDelta() const { return lastTickDelta_; }
    uint32_t lastRenderSequence() const { return lastRenderSequence_; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, lumalink::RuntimePaletteInterface&,
                      const lumalink::render::EffectRenderingContext& timingContext) override
    {
        ++renderCount_;
        lastTickDelta_ = timingContext.tickDelta;
        lastRenderSequence_ = timingContext.renderSequence;
    }

  private:
    uint32_t scheduleHintTicks_ = 1U;
    uint32_t renderCount_ = 0U;
    uint32_t lastTickDelta_ = 0U;
    uint32_t lastRenderSequence_ = 0U;
};

class UnscheduledTestEffect final : public lumalink::render::BaseEffect
{
    public:
        uint32_t typeCode() const override { return 2U; }

    protected:
        void renderEffect(lw::PixelView<lw::Color>&, lumalink::RuntimePaletteInterface&,
                                            const lumalink::render::EffectRenderingContext&) override
        {
        }
};

void test_render_segment_state_skips_until_due_tick()
{
    lumalink::test::PixelSurface surface(4U);
    lumalink::RenderSegmentState segment;
    segment.palette = lumalink::RuntimePalette::parseDynamic("0,000000|255,FFFFFF");
    segment.pixels = surface.view();

    auto effect = std::make_unique<ScheduledTestEffect>(3U);
    ScheduledTestEffect* effectPtr = effect.get();
    segment.effectStages.push_back(std::move(effect));

    const lumalink::render::EffectRenderingContext firstContext{
        .renderSequence = 77U,
        .tickIndex = 10U,
        .tickDelta = 99U,
        .millisecondsPerTick = 33U,
    };

    const lumalink::RenderSegmentState::FrameRenderResult firstResult = segment.renderDueFrame(firstContext);
    TEST_ASSERT_TRUE(firstResult.rendered);
    TEST_ASSERT_TRUE(firstResult.outputShowNeeded);
    TEST_ASSERT_EQUAL_UINT32(1U, effectPtr->renderCount());
    TEST_ASSERT_EQUAL_UINT32(0U, effectPtr->lastTickDelta());
    TEST_ASSERT_EQUAL_UINT32(0U, effectPtr->lastRenderSequence());
    TEST_ASSERT_EQUAL_UINT32(13U, segment.nextEligibleFrameIndex);

    const lumalink::render::EffectRenderingContext skippedContext{
        .renderSequence = 88U,
        .tickIndex = 11U,
        .tickDelta = 55U,
        .millisecondsPerTick = 33U,
    };

    const lumalink::RenderSegmentState::FrameRenderResult skippedResult = segment.renderDueFrame(skippedContext);
    TEST_ASSERT_FALSE(skippedResult.rendered);
    TEST_ASSERT_FALSE(skippedResult.outputShowNeeded);
    TEST_ASSERT_EQUAL_UINT32(1U, effectPtr->renderCount());
    TEST_ASSERT_EQUAL_UINT32(13U, segment.nextEligibleFrameIndex);

    const lumalink::render::EffectRenderingContext dueContext{
        .renderSequence = 99U,
        .tickIndex = 13U,
        .tickDelta = 44U,
        .millisecondsPerTick = 33U,
    };

    const lumalink::RenderSegmentState::FrameRenderResult dueResult = segment.renderDueFrame(dueContext);
    TEST_ASSERT_TRUE(dueResult.rendered);
    TEST_ASSERT_TRUE(dueResult.outputShowNeeded);
    TEST_ASSERT_EQUAL_UINT32(2U, effectPtr->renderCount());
    TEST_ASSERT_EQUAL_UINT32(3U, effectPtr->lastTickDelta());
    TEST_ASSERT_EQUAL_UINT32(1U, effectPtr->lastRenderSequence());
    TEST_ASSERT_EQUAL_UINT32(16U, segment.nextEligibleFrameIndex);
}

void test_base_effect_default_schedule_hint_is_unscheduled()
{
    UnscheduledTestEffect effect;
    TEST_ASSERT_EQUAL_UINT32(std::numeric_limits<uint32_t>::max(),
                             effect.computeScheduleHint(lumalink::render::EffectRenderingContext{}));
}

void test_render_segment_state_nil_effect_renders_next_tick()
{
    lumalink::test::PixelSurface surface(2U);
    lumalink::RenderSegmentState segment;
    segment.palette = lumalink::RuntimePalette::parseDynamic("0,000000|255,FFFFFF");
    segment.pixels = surface.view();
    segment.effectStages.push_back(std::make_unique<lumalink::render::NilEffect>());

    TEST_ASSERT_TRUE(segment.renderDueFrame(lumalink::render::EffectRenderingContext{.tickIndex = 20U}).rendered);
    TEST_ASSERT_EQUAL_UINT32(21U, segment.nextEligibleFrameIndex);

    TEST_ASSERT_TRUE(segment.renderDueFrame(lumalink::render::EffectRenderingContext{.tickIndex = 21U}).rendered);
    TEST_ASSERT_EQUAL_UINT32(22U, segment.nextEligibleFrameIndex);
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
    RUN_TEST(test_base_effect_default_schedule_hint_is_unscheduled);
    RUN_TEST(test_render_segment_state_skips_until_due_tick);
    RUN_TEST(test_render_segment_state_nil_effect_renders_next_tick);
    return UNITY_END();
}

} // namespace

int run_test_a4_render_segment_state()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}