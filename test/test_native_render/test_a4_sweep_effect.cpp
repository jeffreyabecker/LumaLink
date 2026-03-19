#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_sweep_effect
#define tearDown picoled_suite_tearDown_test_a4_sweep_effect
#define main picoled_suite_main_test_a4_sweep_effect
#include "../test_a4_sweep_effect/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_sweep_effect()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_sweep_effect,
                                               picoled_suite_tearDown_test_a4_sweep_effect,
                                               picoled_suite_main_test_a4_sweep_effect);
}