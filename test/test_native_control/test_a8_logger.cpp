#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a8_logger
#define tearDown picoled_suite_tearDown_test_a8_logger
#define main picoled_suite_main_test_a8_logger
#include "../test_a8_logger/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a8_logger()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a8_logger,
                                               picoled_suite_tearDown_test_a8_logger,
                                               picoled_suite_main_test_a8_logger, 0, nullptr);
}