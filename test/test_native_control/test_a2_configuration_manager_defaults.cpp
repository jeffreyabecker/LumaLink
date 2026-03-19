#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_configuration_manager_defaults
#define tearDown picoled_suite_tearDown_test_a2_configuration_manager_defaults
#define main picoled_suite_main_test_a2_configuration_manager_defaults
#include "../test_a2_configuration_manager_defaults/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_configuration_manager_defaults()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_configuration_manager_defaults,
                                               picoled_suite_tearDown_test_a2_configuration_manager_defaults,
                                               picoled_suite_main_test_a2_configuration_manager_defaults, 0,
                                               nullptr);
}