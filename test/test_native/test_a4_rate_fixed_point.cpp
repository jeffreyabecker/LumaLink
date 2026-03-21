#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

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

rendering_rate_t requireParsedRate(const PicoLED::Render::EffectParameterValue& value)
{
    PicoLED::Render::EffectRenderingContext context{};
    const auto [parsed, rate] = readRateValue(value, context);
    TEST_ASSERT_TRUE(parsed);
    return rate;
}

rendering_rate_t requireParsedDurationRate(const PicoLED::Render::EffectParameterValue& value,
                                          PicoLED::Render::EffectRenderingContext context = {})
{
    const auto [parsed, rate] = readCycleDurationValue(value, context);
    TEST_ASSERT_TRUE(parsed);
    return rate;
}

// --- fixed-point construction helpers ---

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

// --- compatibility and duration parsing ---

void test_readRateValue_preserves_raw_rate_compatibility_for_integer_and_float_inputs()
{
    TEST_ASSERT_EQUAL_INT32(1024 * 218, requireParsedRate(makeIntValue(218)).rawValue());
    TEST_ASSERT_EQUAL_INT32(512, requireParsedRate(makeFloatValue(0.5f)).rawValue());
}

void test_readCycleDurationValue_maps_seconds_to_internal_rate()
{
    const PicoLED::Render::EffectRenderingContext context{};
    const rendering_rate_t fromInt = requireParsedDurationRate(makeIntValue(10), context);
    const rendering_rate_t fromFloat = requireParsedDurationRate(makeFloatValue(10.0f), context);
    const rendering_rate_t direct = rateFromCycleDurationSeconds(10.0f, context);

    TEST_ASSERT_TRUE(fromInt == direct);
    TEST_ASSERT_TRUE(fromFloat == direct);
}

void test_readCycleDurationValue_non_positive_values_freeze_animation()
{
    TEST_ASSERT_TRUE(requireParsedDurationRate(makeIntValue(0)).isZero());
    TEST_ASSERT_TRUE(requireParsedDurationRate(makeIntValue(-1)).isZero());
    TEST_ASSERT_TRUE(requireParsedDurationRate(makeFloatValue(0.0f)).isZero());
    TEST_ASSERT_TRUE(requireParsedDurationRate(makeFloatValue(-0.5f)).isZero());
}

// --- phase progression ---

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

// --- schedule hint behavior ---

void test_computeRateBasedScheduleHint_frozen_rate_returns_1()
{
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rendering_rate_t::zero()));
}

void test_computeRateBasedScheduleHint_scales_with_cycle_length_for_duration_defaults()
{
    const PicoLED::Render::EffectRenderingContext context{};

    TEST_ASSERT_EQUAL_UINT32(6U, computeRateBasedScheduleHint(rateFromCycleDurationSeconds(10.0f, context)));
    TEST_ASSERT_EQUAL_UINT32(3U, computeRateBasedScheduleHint(rateFromCycleDurationSeconds(6.0f, context)));
    TEST_ASSERT_EQUAL_UINT32(2U, computeRateBasedScheduleHint(rateFromCycleDurationSeconds(4.0f, context)));
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rateFromCycleDurationSeconds(2.0f, context)));
    TEST_ASSERT_EQUAL_UINT32(1U, computeRateBasedScheduleHint(rateFromCycleDurationSeconds(1.0f, context)));
}

void test_computeRateBasedScheduleHint_raw_rate_compatibility_still_tracks_cycle_length()
{
    // Higher raw rates shorten the cycle and therefore reduce the allowed hint.
    TEST_ASSERT_EQUAL_UINT32(6U, computeRateBasedScheduleHint(rateFromWholeUnits(218)));
    TEST_ASSERT_EQUAL_UINT32(1365U, computeRateBasedScheduleHint(rateFromWholeUnits(1)));
    TEST_ASSERT_EQUAL_UINT32(2730U, computeRateBasedScheduleHint(rateFromRawValue(512)));
    TEST_ASSERT_EQUAL_UINT32(2730U, computeRateBasedScheduleHint(rateFromRawValue(-512)));
}

// --- duration-facing effect contract ---

void test_fill_effect_duration_parameters_match_current_schedule_hint_contract()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeIntValue(10)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    // int values on FillEffect now mean seconds-per-cycle, not raw rate units.
    TEST_ASSERT_EQUAL_UINT32(6U, effect.computeScheduleHint(makeCtx(0U)));
}

void test_fill_effect_integer_and_float_duration_parameters_match()
{
    PicoLED::Render::FillEffect integerEffect;
    PicoLED::Render::FillEffect floatEffect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> integerParams = {
        {ScrollRateParameterId, makeIntValue(10)},
    };
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> floatParams = {
        {ScrollRateParameterId, makeFloatValue(10.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    integerEffect.setParameters(integerParams, parameterContext);
    floatEffect.setParameters(floatParams, parameterContext);

    const uint32_t intHint = integerEffect.computeScheduleHint(makeCtx(0U));
    const uint32_t floatHint = floatEffect.computeScheduleHint(makeCtx(0U));
    TEST_ASSERT_EQUAL_UINT32(6U, intHint);
    TEST_ASSERT_EQUAL_UINT32(intHint, floatHint);
}

void test_fill_effect_shorter_duration_reduces_schedule_hint_to_per_tick_rendering()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeFloatValue(1.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    TEST_ASSERT_EQUAL_UINT32(1U, effect.computeScheduleHint(makeCtx(0U)));
}

void test_fill_effect_non_positive_duration_freezes_but_keeps_schedule_hint_safe()
{
    PicoLED::Render::FillEffect effect;
    std::vector<std::pair<std::string_view, PicoLED::Render::EffectParameterValue>> params = {
        {ScrollRateParameterId, makeFloatValue(0.0f)},
    };
    PicoLED::Render::EffectRenderingContext parameterContext{};
    effect.setParameters(params, parameterContext);

    TEST_ASSERT_EQUAL_UINT32(1U, effect.computeScheduleHint(makeCtx(0U)));
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_rateFromWholeUnits_scales_integer_rate_by_q10_scale);
    RUN_TEST(test_rateFromFloatUnits_rounds_fractional_rates_correctly);
    RUN_TEST(test_rateFromFloatUnits_preserves_negative_rates);
    RUN_TEST(test_readRateValue_preserves_raw_rate_compatibility_for_integer_and_float_inputs);
    RUN_TEST(test_readCycleDurationValue_maps_seconds_to_internal_rate);
    RUN_TEST(test_readCycleDurationValue_non_positive_values_freeze_animation);
    RUN_TEST(test_computeRateIncrement_sub_unit_rate_advances_slower_than_rate1);
    RUN_TEST(test_computeRateIncrement_sub_unit_rate_produces_correct_values_over_longer_span);
    RUN_TEST(test_computeRateIncrement_negative_rate_advances_backward);
    RUN_TEST(test_computeTickCyclePhaseU16_negative_rate_wraps_backward);
    RUN_TEST(test_computeTickPalettePhaseIndex_sub_unit_rate_reaches_phase1_at_double_the_tick);
    RUN_TEST(test_computeRateBasedScheduleHint_frozen_rate_returns_1);
    RUN_TEST(test_computeRateBasedScheduleHint_scales_with_cycle_length_for_duration_defaults);
    RUN_TEST(test_computeRateBasedScheduleHint_raw_rate_compatibility_still_tracks_cycle_length);
    RUN_TEST(test_fill_effect_duration_parameters_match_current_schedule_hint_contract);
    RUN_TEST(test_fill_effect_integer_and_float_duration_parameters_match);
    RUN_TEST(test_fill_effect_shorter_duration_reduces_schedule_hint_to_per_tick_rendering);
    RUN_TEST(test_fill_effect_non_positive_duration_freezes_but_keeps_schedule_hint_safe);
    return UNITY_END();
}

int run_test_a4_rate_fixed_point()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
