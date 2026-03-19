#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a3_output_factory
#define tearDown picoled_suite_tearDown_test_a3_output_factory
#define main picoled_suite_main_test_a3_output_factory
#include "../test_a3_output_factory/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a3_output_factory()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a3_output_factory,
                                               picoled_suite_tearDown_test_a3_output_factory,
                                               picoled_suite_main_test_a3_output_factory, 0, nullptr);
}