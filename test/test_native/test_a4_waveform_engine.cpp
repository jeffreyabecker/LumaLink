#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "render/EffectParameters.h"
#include "render/WaveformEngine.h"

namespace
{

using LumaLink::Render::EffectsHelper::Waveform;
using LumaLink::Render::WaveformEngine::Settings;
using LumaLink::Render::WaveformEngine::waveform_value_t;
LumaLink::Render::EffectRenderingContext
makeTimingContext(const uint32_t positionUnits, const uint32_t renderSequence = 0U, const uint32_t tickQuantum = 1U)
{
    const uint32_t quantum = tickQuantum == 0U ? 1U : tickQuantum;
    return LumaLink::Render::EffectRenderingContext{
        .renderSequence = renderSequence,
        .tickIndex = positionUnits / quantum,
    };
}

void test_waveform_engine_phase_offset_shifts_pulse_phase()
{
    Settings settings;
    settings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(1000);
    settings.waveform = Waveform::Pulse;
    settings.phaseOffsetFraction = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);

    const waveform_value_t levelAtStart =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(0U, 0U), settings);
    const waveform_value_t levelAtHalfCycle =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(0U, levelAtStart);
    TEST_ASSERT_EQUAL_UINT16(65535U, levelAtHalfCycle);
}

void test_waveform_engine_phase_skew_controls_pulse_duty_window()
{
    Settings settings;
    settings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(1000);
    settings.waveform = Waveform::Pulse;
    settings.phaseSkew = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);

    const waveform_value_t earlyLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(200U, 200U), settings);
    const waveform_value_t lateLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(300U, 300U), settings);

    TEST_ASSERT_EQUAL_UINT16(65535U, earlyLevel);
    TEST_ASSERT_EQUAL_UINT16(0U, lateLevel);
}

void test_waveform_engine_phase_skew_moves_triangle_low_point()
{
    Settings symmetricSettings;
    symmetricSettings.waveform = Waveform::Triangle;
    symmetricSettings.phaseSkew = LumaLink::Render::WaveformEngine::SymmetricPhaseSkewValue;

    Settings skewedSettings = symmetricSettings;
    skewedSettings.phaseSkew = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);

    const waveform_value_t symmetricLevel =
        LumaLink::Render::WaveformEngine::computeLevelForPhase(16384U, symmetricSettings);
    const waveform_value_t skewedLevel = LumaLink::Render::WaveformEngine::computeLevelForPhase(16384U, skewedSettings);

    TEST_ASSERT_TRUE(skewedLevel < symmetricLevel);
    TEST_ASSERT_TRUE(skewedLevel <= 2U);
}

void test_waveform_engine_zero_phase_skew_collapse_keeps_only_initial_pulse_sample()
{
    Settings settings;
    settings.waveform = Waveform::Pulse;
    settings.phaseSkew = 0U;

    const waveform_value_t initialLevel = LumaLink::Render::WaveformEngine::computeLevelForPhase(0U, settings);
    const waveform_value_t secondLevel = LumaLink::Render::WaveformEngine::computeLevelForPhase(1U, settings);

    TEST_ASSERT_EQUAL_UINT16(65535U, initialLevel);
    TEST_ASSERT_EQUAL_UINT16(0U, secondLevel);
}

void test_waveform_engine_full_phase_skew_collapse_keeps_only_final_pulse_sample_low()
{
    Settings settings;
    settings.waveform = Waveform::Pulse;
    settings.phaseSkew = LumaLink::Render::WaveformEngine::UnitIntervalMax;

    const waveform_value_t penultimateLevel = LumaLink::Render::WaveformEngine::computeLevelForPhase(65534U, settings);
    const waveform_value_t finalLevel = LumaLink::Render::WaveformEngine::computeLevelForPhase(65535U, settings);

    TEST_ASSERT_EQUAL_UINT16(65535U, penultimateLevel);
    TEST_ASSERT_EQUAL_UINT16(0U, finalLevel);
}

void test_waveform_engine_minimum_and_maximum_levels_bound_output()
{
    Settings settings;
    settings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(1000);
    settings.waveform = Waveform::Pulse;
    settings.minimumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);
    settings.maximumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);

    const waveform_value_t highLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(0U, 0U), settings);
    const waveform_value_t lowLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f), highLevel);
    TEST_ASSERT_EQUAL_UINT16(LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f), lowLevel);
}

void test_waveform_engine_swaps_reversed_minimum_and_maximum_levels()
{
    Settings settings;
    settings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(1000);
    settings.waveform = Waveform::Pulse;
    settings.minimumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.80f);
    settings.maximumLevel = LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.20f);

    const waveform_value_t highLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(0U, 0U), settings);
    const waveform_value_t lowLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.80f), highLevel);
    TEST_ASSERT_EQUAL_UINT16(LumaLink::Render::EffectsHelper::sanitizeUnitIntervalU16(0.20f), lowLevel);
}

void test_waveform_engine_negative_cycle_rate_runs_backward()
{
    Settings forwardSettings;
    forwardSettings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(1000);
    forwardSettings.waveform = Waveform::Pulse;

    Settings reverseSettings = forwardSettings;
    reverseSettings.cycleRate = LumaLink::Render::EffectsHelper::rateFromWholeUnits(-1000);

    const waveform_value_t forwardLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(200U, 200U), forwardSettings);
    const waveform_value_t reverseLevel =
        LumaLink::Render::WaveformEngine::computeLevel(makeTimingContext(200U, 200U), reverseSettings);

    TEST_ASSERT_EQUAL_UINT16(65535U, forwardLevel);
    TEST_ASSERT_EQUAL_UINT16(0U, reverseLevel);
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_waveform_engine_phase_offset_shifts_pulse_phase);
    RUN_TEST(test_waveform_engine_phase_skew_controls_pulse_duty_window);
    RUN_TEST(test_waveform_engine_phase_skew_moves_triangle_low_point);
    RUN_TEST(test_waveform_engine_zero_phase_skew_collapse_keeps_only_initial_pulse_sample);
    RUN_TEST(test_waveform_engine_full_phase_skew_collapse_keeps_only_final_pulse_sample_low);
    RUN_TEST(test_waveform_engine_minimum_and_maximum_levels_bound_output);
    RUN_TEST(test_waveform_engine_swaps_reversed_minimum_and_maximum_levels);
    RUN_TEST(test_waveform_engine_negative_cycle_rate_runs_backward);
    return UNITY_END();
}

int run_test_a4_waveform_engine()
{
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}