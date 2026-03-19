#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_message_bus
#define tearDown picoled_suite_tearDown_test_a2_message_bus
#define main picoled_suite_main_test_a2_message_bus
#include "../test_a2_message_bus/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_message_bus()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_message_bus,
                                               picoled_suite_tearDown_test_a2_message_bus,
                                               picoled_suite_main_test_a2_message_bus, 0, nullptr);
}