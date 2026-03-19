#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_configuration_manager_roundtrip
#define tearDown picoled_suite_tearDown_test_a2_configuration_manager_roundtrip
#define main picoled_suite_main_test_a2_configuration_manager_roundtrip
#include "../test_a2_configuration_manager_roundtrip/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_configuration_manager_roundtrip()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_configuration_manager_roundtrip,
                                               picoled_suite_tearDown_test_a2_configuration_manager_roundtrip,
                                               picoled_suite_main_test_a2_configuration_manager_roundtrip, 0,
                                               nullptr);
}