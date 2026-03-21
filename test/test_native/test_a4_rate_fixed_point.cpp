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

// --- rateFromWholeUnits and rateFromFloatUnits ---

void test_rateFromWholeUnits_scales_integer_rate_by_q10_scale()
{
    TEST_ASSERT_EQUAL_INT32(0, rateFromWholeUnits(0).rawValue());
    TEST_ASSERT_EQUAL_INT32(1024, rateFromWholeUnits(1).rawValue());
    TEST_ASSERT_EQUAL_INT32(1024 * 218, rateFromWholeUnits(218).rawValue());
    TEST_ASSERT_EQUAL_INT32(1024 * 2185, rateFromWholeUnits(2185).rawValue());
    TEST_ASSERT_EQUAL_INT32(-1024, rateFromWholeUnits(-1).rawValue());
}

void test_rateFromFloatUnits_rounds_fractional_rates_correctly()
{
    TEST_ASSERT_EQUAL_INT32(0, rateFromFloatUnits(0.0f).rawValue());
    TEST_ASSERT_EQUAL_INT32(512, rateFromFloatUnits(0.5f).rawValue());         // 0.5 * 1024 = 512
    TEST_ASSERT_EQUAL_INT32(1, rateFromFloatUnits(1.0f / 1024.0f).rawValue()); // minimum positive sub-1 unit
    TEST_ASSERT_EQUAL_INT32(1024 * 218, rateFromFloatUnits(218.0f).rawValue());
}

void test_rateFromFloatUnits_preserves_negative_rates()
{
    TEST_ASSERT_EQUAL_INT32(-1024, rateFromFloatUnits(-1.0f).rawValue());
    TEST_ASSERT_EQUAL_INT32(-512, rateFromFloatUnits(-0.5f).rawValue());
    TEST_ASSERT_EQUAL_INT32(-1, rateFromFloatUnits(-1.0f / 1024.0f).rawValue());
}

// --- RATE-13: sub-unit rate phase progression ---

void test_computeRateIncrement_sub_unit_rate_advances_slower_than_rate1()
{
    // raw=512 (rate 0.5): phase increment at tick=1 is 0, at tick=2 is 1.
    // raw=1024 (rate 1):  phase increment at tick=1 is 1, at tick=2 is 2.
    TEST_ASSERT_EQUAL_INT64(0, computeRateIncrement(1U, rateFromRawValue(512)));
    TEST_ASSERT_EQUAL_INT64(1, computeRateIncrement(2U, rateFromRawValue(512)));
    TEST_ASSERT_EQUAL_INT64(1, computeRateIncrement(1U, rateFromRawValue(1024)));
    TEST_ASSERT_EQUAL_INT64(2, computeRateIncrement(2U, rateFromRawValue(1024)));
}

void test_computeRateIncrement_sub_unit_rate_produces_correct_values_over_longer_span()
{
    // raw=512 (rate 0.5): tick=64 → (64*512)>>10 = 32.
    // raw=1024 (rate 1): tick=64 → (64*1024)>>10 = 64. Exactly 2x faster.
    TEST_ASSERT_EQUAL_INT64(32, computeRateIncrement(64U, rateFromRawValue(512)));
    TEST_ASSERT_EQUAL_INT64(64, computeRateIncrement(64U, rateFromRawValue(1024)));
}

void test_computeRateIncrement_negative_rate_advances_backward()
{
    TEST_ASSERT_EQUAL_INT64(-1, computeRateIncrement(1U, rateFromRawValue(-1024)));
    TEST_ASSERT_EQUAL_INT64(-32, computeRateIncrement(64U, rateFromRawValue(-512)));
}

void test_computeTickCyclePhaseU16_negative_rate_wraps_backward()
{
    TEST_ASSERT_EQUAL_UINT16(65535U, computeTickCyclePhaseU16(makeCtx(1U), rateFromWholeUnits(-1)));
    TEST_ASSERT_EQUAL_UINT16(65534U, computeTickCyclePhaseU16(makeCtx(2U), rateFromWholeUnits(-1)));
}

void test_computeTickPalettePhaseIndex_sub_unit_rate_reaches_phase1_at_double_the_tick()
{
    // Rate 0.5 should produce exactly half the phase advance of rate 1 at the
    // same tick, and should match rate-1's phase at double the tick count.  Both assertions
    // hold regardless of the configured PaletteDomainMaxIndex.
    constexpr uint32_t T = 256U;
    const size_t phaseRate1AtT = computeTickPalettePhaseIndex(makeCtx(T), rateFromWholeUnits(1));
    const size_t phaseHalfAtT = computeTickPalettePhaseIndex(makeCtx(T), rateFromRawValue(512));
    const size_t phaseHalfAt2T = computeTickPalettePhaseIndex(makeCtx(T * 2U), rateFromRawValue(512));

    // Sub-1 rate is strictly slower at the same tick.
    TEST_ASSERT_TRUE(phaseHalfAtT < phaseRate1AtT);
    // At double the tick the sub-1 rate has caught up to where rate-1 was at T.
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(phaseRate1AtT), static_cast<uint32_t>(phaseHalfAt2T));
}

// --- RATE-14: schedule hint for fractional rates ---

void test_computeRateBasedScheduleHint_frozen_rate_returns_1()
{
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rendering_rate_t::zero()));
}

void test_computeRateBasedScheduleHint_sub_unit_rates_return_ticks_per_advance()
{
    // raw=512 (rate 0.5): hint = 1024/512 = 2  → phase advances once every 2 ticks.
    TEST_ASSERT_EQUAL_UINT32(2U, computeRateBasedScheduleHint(rateFromRawValue(512)));
    // raw=1 (rate 1/1024): hint = 1024/1 = 1024.
    TEST_ASSERT_EQUAL_UINT32(1024U, computeRateBasedScheduleHint(rateFromRawValue(1)));
    // raw=1023 (just below rate-1 boundary): hint = 1024/1023 = 1 (integer division).
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rateFromRawValue(1023)));
    TEST_ASSERT_EQUAL_UINT32(2U, computeRateBasedScheduleHint(rateFromRawValue(-512)));
}

void test_computeRateBasedScheduleHint_integer_rate_uses_density_window()
{
    // rate 218: 218/32 = 6 (using default density=32).
    TEST_ASSERT_EQUAL_UINT32(6U, computeRateBasedScheduleHint(rateFromWholeUnits(218)));
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rateFromWholeUnits(1)));
}

// --- RATE-15: mixed integer and float parameter parsing ---

void test_fill_effect_integer_phase_rate_param_maps_to_fixed_rate()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeIntValue(218)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    // int 218 → fixed-point rate 218*1024 → scheduleHint = 6.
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

    // Both must produce identical schedule hints.
    const uint32_t intHint = intEffect.computeScheduleHint(makeCtx(0U));
    const uint32_t floatHint = floatEffect.computeScheduleHint(makeCtx(0U));
    TEST_ASSERT_EQUAL_UINT32(6U, intHint);
    TEST_ASSERT_EQUAL_UINT32(intHint, floatHint);
}

void test_fill_effect_float_fractional_phase_rate_param_routes_to_sub_unit_rate()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeFloatValue(0.5f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    // float 0.5 → fixed-point raw 512 → sub-unit path: hint = 1024/512 = 2.
    TEST_ASSERT_EQUAL_UINT32(2U, effect.computeScheduleHint(makeCtx(0U)));
}

void test_fill_effect_negative_phase_rate_param_routes_to_reverse_fixed_rate()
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
    RUN_TEST(test_rateFromWholeUnits_scales_integer_rate_by_q10_scale);
    RUN_TEST(test_rateFromFloatUnits_rounds_fractional_rates_correctly);
    RUN_TEST(test_rateFromFloatUnits_preserves_negative_rates);
    RUN_TEST(test_computeRateIncrement_sub_unit_rate_advances_slower_than_rate1);
    RUN_TEST(test_computeRateIncrement_sub_unit_rate_produces_correct_values_over_longer_span);
    RUN_TEST(test_computeRateIncrement_negative_rate_advances_backward);
    RUN_TEST(test_computeTickCyclePhaseU16_negative_rate_wraps_backward);
    RUN_TEST(test_computeTickPalettePhaseIndex_sub_unit_rate_reaches_phase1_at_double_the_tick);
    RUN_TEST(test_computeRateBasedScheduleHint_frozen_rate_returns_1);
    RUN_TEST(test_computeRateBasedScheduleHint_sub_unit_rates_return_ticks_per_advance);
    RUN_TEST(test_computeRateBasedScheduleHint_integer_rate_uses_density_window);
    RUN_TEST(test_fill_effect_integer_phase_rate_param_maps_to_fixed_rate);
    RUN_TEST(test_fill_effect_float_phase_rate_param_matches_integer_for_whole_rates);
    RUN_TEST(test_fill_effect_float_fractional_phase_rate_param_routes_to_sub_unit_rate);
    RUN_TEST(test_fill_effect_negative_phase_rate_param_routes_to_reverse_fixed_rate);
    return UNITY_END();
}

int run_test_a4_rate_fixed_point()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
