#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a2_rendering_message_phase_f
#define tearDown picoled_suite_tearDown_test_a2_rendering_message_phase_f
#define main picoled_suite_main_test_a2_rendering_message_phase_f
#include "../test_a2_rendering_message_phase_f/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a2_rendering_message_phase_f()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a2_rendering_message_phase_f,
                                               picoled_suite_tearDown_test_a2_rendering_message_phase_f,
                                               picoled_suite_main_test_a2_rendering_message_phase_f, 0,
                                               nullptr);
}