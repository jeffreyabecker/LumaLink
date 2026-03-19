#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_effect_manager
#define tearDown picoled_suite_tearDown_test_a4_effect_manager
#define main picoled_suite_main_test_a4_effect_manager
#include "../test_a4_effect_manager/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_effect_manager()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_effect_manager,
                                               picoled_suite_tearDown_test_a4_effect_manager,
                                               picoled_suite_main_test_a4_effect_manager);
}