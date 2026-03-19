#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_fill_effect
#define tearDown picoled_suite_tearDown_test_a4_fill_effect
#define main picoled_suite_main_test_a4_fill_effect
#include "../test_a4_fill_effect/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_fill_effect()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_fill_effect,
                                               picoled_suite_tearDown_test_a4_fill_effect,
                                               picoled_suite_main_test_a4_fill_effect);
}