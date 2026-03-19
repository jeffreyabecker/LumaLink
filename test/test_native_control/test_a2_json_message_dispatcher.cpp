#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_json_message_dispatcher
#define tearDown picoled_suite_tearDown_test_a2_json_message_dispatcher
#define main picoled_suite_main_test_a2_json_message_dispatcher
#include "../test_a2_json_message_dispatcher/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_json_message_dispatcher()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_json_message_dispatcher,
                                               picoled_suite_tearDown_test_a2_json_message_dispatcher,
                                               picoled_suite_main_test_a2_json_message_dispatcher, 0, nullptr);
}