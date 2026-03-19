#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a1_hardware_manager_resources
#define tearDown picoled_suite_tearDown_test_a1_hardware_manager_resources
#define main picoled_suite_main_test_a1_hardware_manager_resources
#include "../test_a1_hardware_manager_resources/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a1_hardware_manager_resources()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a1_hardware_manager_resources,
                                               picoled_suite_tearDown_test_a1_hardware_manager_resources,
                                               picoled_suite_main_test_a1_hardware_manager_resources, 0, nullptr);
}