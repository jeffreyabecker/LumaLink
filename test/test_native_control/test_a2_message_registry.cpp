#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_message_registry
#define tearDown picoled_suite_tearDown_test_a2_message_registry
#define main picoled_suite_main_test_a2_message_registry
#include "../test_a2_message_registry/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_message_registry()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_message_registry,
                                               picoled_suite_tearDown_test_a2_message_registry,
                                               picoled_suite_main_test_a2_message_registry);
}