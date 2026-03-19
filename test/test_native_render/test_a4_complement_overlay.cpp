#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_complement_overlay
#define tearDown picoled_suite_tearDown_test_a4_complement_overlay
#define main picoled_suite_main_test_a4_complement_overlay
#include "../test_a4_complement_overlay/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_complement_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_complement_overlay,
                                               picoled_suite_tearDown_test_a4_complement_overlay,
                                               picoled_suite_main_test_a4_complement_overlay);
}