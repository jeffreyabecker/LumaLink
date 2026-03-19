#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a5_palette_manager
#define tearDown picoled_suite_tearDown_test_a5_palette_manager
#define main picoled_suite_main_test_a5_palette_manager
#include "../test_a5_palette_manager/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a5_palette_manager()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a5_palette_manager,
                                               picoled_suite_tearDown_test_a5_palette_manager,
                                               picoled_suite_main_test_a5_palette_manager, 0, nullptr);
}