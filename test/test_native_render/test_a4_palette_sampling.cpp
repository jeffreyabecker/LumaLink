#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_palette_sampling
#define tearDown picoled_suite_tearDown_test_a4_palette_sampling
#define main picoled_suite_main_test_a4_palette_sampling
#include "../test_a4_palette_sampling/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_palette_sampling()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_palette_sampling,
                                               picoled_suite_tearDown_test_a4_palette_sampling,
                                               picoled_suite_main_test_a4_palette_sampling, 0, nullptr);
}