#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_waveform_engine
#define tearDown picoled_suite_tearDown_test_a4_waveform_engine
#define main picoled_suite_main_test_a4_waveform_engine
#include "../test_a4_waveform_engine/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_waveform_engine()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_waveform_engine,
                                               picoled_suite_tearDown_test_a4_waveform_engine,
                                               picoled_suite_main_test_a4_waveform_engine);
}