#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_preset_value_store
#define tearDown picoled_suite_tearDown_test_a2_preset_value_store
#define main picoled_suite_main_test_a2_preset_value_store
#include "../test_a2_preset_value_store/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_preset_value_store()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_preset_value_store,
                                               picoled_suite_tearDown_test_a2_preset_value_store,
                                               picoled_suite_main_test_a2_preset_value_store, 0, nullptr);
}