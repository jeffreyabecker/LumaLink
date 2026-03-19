#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a6_serial_stream_framer
#define tearDown picoled_suite_tearDown_test_a6_serial_stream_framer
#define main picoled_suite_main_test_a6_serial_stream_framer
#include "../test_a6_serial_stream_framer/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a6_serial_stream_framer()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a6_serial_stream_framer,
                                               picoled_suite_tearDown_test_a6_serial_stream_framer,
                                               picoled_suite_main_test_a6_serial_stream_framer, 0, nullptr);
}