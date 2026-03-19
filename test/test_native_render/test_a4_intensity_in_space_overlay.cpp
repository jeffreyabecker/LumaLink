#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_intensity_in_space_overlay
#define tearDown picoled_suite_tearDown_test_a4_intensity_in_space_overlay
#define main picoled_suite_main_test_a4_intensity_in_space_overlay
#include "../test_a4_intensity_in_space_overlay/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_intensity_in_space_overlay()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_intensity_in_space_overlay,
                                               picoled_suite_tearDown_test_a4_intensity_in_space_overlay,
                                               picoled_suite_main_test_a4_intensity_in_space_overlay);
}