#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "render/BaseEffect.h"
#include "render/EffectParameters.h"
#include "render/EffectsHelper.h"
#include "render/FillEffect.h"

namespace
{

using namespace PicoLED::Render::EffectsHelper;

PicoLED::Render::EffectRenderingContext makeCtx(const uint32_t tickIndex)
{
    return PicoLED::Render::EffectRenderingContext{.renderSequence = tickIndex, .tickIndex = tickIndex};
}

PicoLED::Render::EffectParameterValue makeIntValue(const int32_t v)
{
    return PicoLED::Render::EffectParameterValue{v};
}

PicoLED::Render::EffectParameterValue makeFloatValue(const float v)
{
    return PicoLED::Render::EffectParameterValue{v};
}

// --- rateToQ5 and floatToRateQ5 ---

void test_rateToQ5_scales_integer_rate_by_32()
{
    TEST_ASSERT_EQUAL_INT32(0, rateToQ5(0));
    TEST_ASSERT_EQUAL_INT32(32, rateToQ5(1));
    TEST_ASSERT_EQUAL_INT32(32 * 218, rateToQ5(218));
    TEST_ASSERT_EQUAL_INT32(32 * 2185, rateToQ5(2185));
    TEST_ASSERT_EQUAL_INT32(-32, rateToQ5(-1));
}

void test_floatToRateQ5_rounds_fractional_rates_correctly()
{
    TEST_ASSERT_EQUAL_INT32(0, floatToRateQ5(0.0f));
    TEST_ASSERT_EQUAL_INT32(16, floatToRateQ5(0.5f));        // 0.5 * 32 = 16
    TEST_ASSERT_EQUAL_INT32(1, floatToRateQ5(1.0f / 32.0f)); // minimum positive sub-1 unit
    TEST_ASSERT_EQUAL_INT32(32 * 218, floatToRateQ5(218.0f));
}

void test_floatToRateQ5_preserves_negative_rates()
{
    TEST_ASSERT_EQUAL_INT32(-32, floatToRateQ5(-1.0f));
    TEST_ASSERT_EQUAL_INT32(-16, floatToRateQ5(-0.5f));
    TEST_ASSERT_EQUAL_INT32(-1, floatToRateQ5(-1.0f / 32.0f));
}

// --- RATE-13: sub-1 rate phase progression ---

void test_computeRateIncrement_sub1_q5_advances_slower_than_rate1()
{
    // Q5=16 (rate 0.5): phase increment at tick=1 is 0, at tick=2 is 1.
    // Q5=32 (rate 1):   phase increment at tick=1 is 1, at tick=2 is 2.
    TEST_ASSERT_EQUAL_INT64(0, computeRateIncrement(1U, 16));
    TEST_ASSERT_EQUAL_INT64(1, computeRateIncrement(2U, 16));
    TEST_ASSERT_EQUAL_INT64(1, computeRateIncrement(1U, 32));
    TEST_ASSERT_EQUAL_INT64(2, computeRateIncrement(2U, 32));
}

void test_computeRateIncrement_sub1_q5_produces_correct_values_over_longer_span()
{
    // Q5=16 (rate 0.5): tick=64 → (64*16)>>5 = 32.
    // Q5=32 (rate 1):   tick=64 → (64*32)>>5 = 64.  Exactly 2x faster.
    TEST_ASSERT_EQUAL_INT64(32, computeRateIncrement(64U, 16));
    TEST_ASSERT_EQUAL_INT64(64, computeRateIncrement(64U, 32));
}

void test_computeRateIncrement_negative_q5_advances_backward()
{
    TEST_ASSERT_EQUAL_INT64(-1, computeRateIncrement(1U, -32));
    TEST_ASSERT_EQUAL_INT64(-32, computeRateIncrement(64U, -16));
}

void test_computeTickCyclePhaseU16_negative_rate_wraps_backward()
{
    TEST_ASSERT_EQUAL_UINT16(65535U, computeTickCyclePhaseU16(makeCtx(1U), rateToQ5(-1)));
    TEST_ASSERT_EQUAL_UINT16(65534U, computeTickCyclePhaseU16(makeCtx(2U), rateToQ5(-1)));
}

void test_computeTickPalettePhaseIndex_sub1_rate_reaches_phase1_at_double_the_tick()
{
    // Rate 0.5 (Q5=16) should produce exactly half the phase advance of rate 1 (Q5=32) at the
    // same tick, and should match rate-1's phase at double the tick count.  Both assertions
    // hold regardless of the configured PaletteDomainMaxIndex.
    constexpr uint32_t T = 256U;
    const size_t phaseRate1AtT = computeTickPalettePhaseIndex(makeCtx(T), rateToQ5(1U));
    const size_t phaseHalfAtT = computeTickPalettePhaseIndex(makeCtx(T), 16U);
    const size_t phaseHalfAt2T = computeTickPalettePhaseIndex(makeCtx(T * 2U), 16U);

    // Sub-1 rate is strictly slower at the same tick.
    TEST_ASSERT_TRUE(phaseHalfAtT < phaseRate1AtT);
    // At double the tick the sub-1 rate has caught up to where rate-1 was at T.
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(phaseRate1AtT), static_cast<uint32_t>(phaseHalfAt2T));
}

// --- RATE-14: schedule hint for fractional rates ---

void test_computeRateBasedScheduleHint_frozen_rate_returns_1()
{
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(0U));
}

void test_computeRateBasedScheduleHint_sub1_rates_return_ticks_per_advance()
{
    // Q5=16 (rate 0.5): hint = 32/16 = 2  → phase advances once every 2 ticks.
    TEST_ASSERT_EQUAL_UINT32(2U, computeRateBasedScheduleHint(16));
    // Q5=1 (rate 1/32): hint = 32/1 = 32  → phase advances once every 32 ticks.
    TEST_ASSERT_EQUAL_UINT32(32U, computeRateBasedScheduleHint(1));
    // Q5=31 (just below rate-1 boundary): hint = 32/31 = 1 (integer division).
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(31));
    TEST_ASSERT_EQUAL_UINT32(2U, computeRateBasedScheduleHint(-16));
}

void test_computeRateBasedScheduleHint_integer_rate_uses_density_window()
{
    // Q5=6976 = rateToQ5(218): (218)/32 = 6 (using default density=32).
    TEST_ASSERT_EQUAL_UINT32(6U, computeRateBasedScheduleHint(rateToQ5(218U)));
    // Q5=32 = rateToQ5(1): max(1, 1/32) = 1.
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rateToQ5(1U)));
}

// --- RATE-15: mixed integer and float parameter parsing ---

void test_fill_effect_integer_phase_rate_param_maps_to_q5()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeIntValue(218)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    // int 218 → rateToQ5(218) = 6976 → scheduleHint = 6.
    TEST_ASSERT_EQUAL_UINT32(6U, effect.computeScheduleHint(makeCtx(0U)));
}

void test_fill_effect_float_phase_rate_param_matches_integer_for_whole_rates()
{
    PicoLED::Render::FillEffect intEffect;
    PicoLED::Render::FillEffect floatEffect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> intParams = {
        {ScrollRateParameterId, makeIntValue(218)},
    };
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> floatParams = {
        {ScrollRateParameterId, makeFloatValue(218.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    intEffect.setParameters(intParams, parameterContext);
    floatEffect.setParameters(floatParams, parameterContext);

    // Both must produce identical schedule hints: Q5=6976 → hint=6.
    const uint32_t intHint = intEffect.computeScheduleHint(makeCtx(0U));
    const uint32_t floatHint = floatEffect.computeScheduleHint(makeCtx(0U));
    TEST_ASSERT_EQUAL_UINT32(6U, intHint);
    TEST_ASSERT_EQUAL_UINT32(intHint, floatHint);
}

void test_fill_effect_float_fractional_phase_rate_param_routes_to_sub1_q5()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeFloatValue(0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    // float 0.5 → floatToRateQ5(0.5) = 16 → sub-1 path: hint = 32/16 = 2.
    TEST_ASSERT_EQUAL_UINT32(2U, effect.computeScheduleHint(makeCtx(0U)));
}

void test_fill_effect_negative_phase_rate_param_routes_to_reverse_q5()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeFloatValue(-0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    TEST_ASSERT_EQUAL_UINT32(2U, effect.computeScheduleHint(makeCtx(0U)));
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_rateToQ5_scales_integer_rate_by_32);
    RUN_TEST(test_floatToRateQ5_rounds_fractional_rates_correctly);
    RUN_TEST(test_floatToRateQ5_preserves_negative_rates);
    RUN_TEST(test_computeRateIncrement_sub1_q5_advances_slower_than_rate1);
    RUN_TEST(test_computeRateIncrement_sub1_q5_produces_correct_values_over_longer_span);
    RUN_TEST(test_computeRateIncrement_negative_q5_advances_backward);
    RUN_TEST(test_computeTickCyclePhaseU16_negative_rate_wraps_backward);
    RUN_TEST(test_computeTickPalettePhaseIndex_sub1_rate_reaches_phase1_at_double_the_tick);
    RUN_TEST(test_computeRateBasedScheduleHint_frozen_rate_returns_1);
    RUN_TEST(test_computeRateBasedScheduleHint_sub1_rates_return_ticks_per_advance);
    RUN_TEST(test_computeRateBasedScheduleHint_integer_rate_uses_density_window);
    RUN_TEST(test_fill_effect_integer_phase_rate_param_maps_to_q5);
    RUN_TEST(test_fill_effect_float_phase_rate_param_matches_integer_for_whole_rates);
    RUN_TEST(test_fill_effect_float_fractional_phase_rate_param_routes_to_sub1_q5);
    RUN_TEST(test_fill_effect_negative_phase_rate_param_routes_to_reverse_q5);
    return UNITY_END();
}

int run_test_a4_rate_fixed_point()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
