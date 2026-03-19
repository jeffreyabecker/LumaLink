#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_palette_config_phase_a
#define tearDown picoled_suite_tearDown_test_a4_palette_config_phase_a
#define main picoled_suite_main_test_a4_palette_config_phase_a
#include "../test_a4_palette_config_phase_a/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_palette_config_phase_a()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_palette_config_phase_a,
                                               picoled_suite_tearDown_test_a4_palette_config_phase_a,
                                               picoled_suite_main_test_a4_palette_config_phase_a, 0, nullptr);
}