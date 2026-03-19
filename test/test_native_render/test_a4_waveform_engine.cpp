#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "render/EffectTimingContext.h"
#include "render/WaveformEngine.h"

namespace
{

using PicoLED::Render::EffectsHelper::Waveform;
using PicoLED::Render::WaveformEngine::Settings;
PicoLED::Render::EffectTimingContext makeTimingContext(const uint32_t timingPositionMs,
                                                       const uint32_t renderSequence = 0U,
                                                       const uint32_t cadenceQuantumMs = 1U)
{
    const uint32_t quantum = cadenceQuantumMs == 0U ? 1U : cadenceQuantumMs;
    return PicoLED::Render::EffectTimingContext{
        .renderSequence = renderSequence,
        .cadenceIndex = timingPositionMs / quantum,
        .cadenceQuantumMs = quantum,
    };
}

void test_waveform_engine_phase_offset_shifts_pulse_phase()
{
    Settings settings;
    settings.cycleRate = 1000;
    settings.waveform = Waveform::Pulse;
    settings.phaseOffsetFraction = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);

    const uint16_t levelAtStart = PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(0U, 0U), settings);
    const uint16_t levelAtHalfCycle =
        PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(0U, levelAtStart);
    TEST_ASSERT_EQUAL_UINT16(65535U, levelAtHalfCycle);
}

void test_waveform_engine_phase_skew_controls_pulse_duty_window()
{
    Settings settings;
    settings.cycleRate = 1000;
    settings.waveform = Waveform::Pulse;
    settings.phaseSkew = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);

    const uint16_t earlyLevel =
        PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(200U, 200U), settings);
    const uint16_t lateLevel =
        PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(300U, 300U), settings);

    TEST_ASSERT_EQUAL_UINT16(65535U, earlyLevel);
    TEST_ASSERT_EQUAL_UINT16(0U, lateLevel);
}

void test_waveform_engine_phase_skew_moves_triangle_low_point()
{
    Settings symmetricSettings;
    symmetricSettings.cycleRate = 1000;
    symmetricSettings.waveform = Waveform::Triangle;
    symmetricSettings.phaseSkew = PicoLED::Render::WaveformEngine::SymmetricPhaseSkewU16;

    Settings skewedSettings = symmetricSettings;
    skewedSettings.phaseSkew = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);

    const uint16_t symmetricLevel =
        PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(250U, 250U), symmetricSettings);
    const uint16_t skewedLevel =
        PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(250U, 250U), skewedSettings);

    TEST_ASSERT_TRUE(skewedLevel < symmetricLevel);
    TEST_ASSERT_TRUE(skewedLevel <= 2U);
}

void test_waveform_engine_minimum_and_maximum_levels_bound_output()
{
    Settings settings;
    settings.cycleRate = 1000;
    settings.waveform = Waveform::Pulse;
    settings.minimumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f);
    settings.maximumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f);

    const uint16_t highLevel = PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(0U, 0U), settings);
    const uint16_t lowLevel = PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.75f), highLevel);
    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.25f), lowLevel);
}

void test_waveform_engine_swaps_reversed_minimum_and_maximum_levels()
{
    Settings settings;
    settings.cycleRate = 1000;
    settings.waveform = Waveform::Pulse;
    settings.minimumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.80f);
    settings.maximumLevel = PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.20f);

    const uint16_t highLevel = PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(0U, 0U), settings);
    const uint16_t lowLevel = PicoLED::Render::WaveformEngine::computeLevelU16(makeTimingContext(500U, 500U), settings);

    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.80f), highLevel);
    TEST_ASSERT_EQUAL_UINT16(PicoLED::Render::EffectsHelper::sanitizeUnitIntervalU16(0.20f), lowLevel);
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_waveform_engine_phase_offset_shifts_pulse_phase);
    RUN_TEST(test_waveform_engine_phase_skew_controls_pulse_duty_window);
    RUN_TEST(test_waveform_engine_phase_skew_moves_triangle_low_point);
    RUN_TEST(test_waveform_engine_minimum_and_maximum_levels_bound_output);
    RUN_TEST(test_waveform_engine_swaps_reversed_minimum_and_maximum_levels);
    return UNITY_END();
}

int run_test_a4_waveform_engine()
{
    return PicoLED::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}