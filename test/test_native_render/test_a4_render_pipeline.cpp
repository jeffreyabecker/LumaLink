#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_render_pipeline
#define tearDown picoled_suite_tearDown_test_a4_render_pipeline
#define main picoled_suite_main_test_a4_render_pipeline
#include "../test_a4_render_pipeline/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_render_pipeline()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_render_pipeline,
                                               picoled_suite_tearDown_test_a4_render_pipeline,
                                               picoled_suite_main_test_a4_render_pipeline, 0, nullptr);
}