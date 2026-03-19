#include "../support/include/ConsolidatedNativeSuite.h"

#define setUp picoled_suite_setUp_test_a4_fire_chroma_palette
#define tearDown picoled_suite_tearDown_test_a4_fire_chroma_palette
#define main picoled_suite_main_test_a4_fire_chroma_palette
#include "../test_a4_fire_chroma_palette/test_main.cpp"
#undef main
#undef tearDown
#undef setUp

int run_test_a4_fire_chroma_palette()
{
    return PicoLED::Test::runConsolidatedSuite(picoled_suite_setUp_test_a4_fire_chroma_palette,
                                               picoled_suite_tearDown_test_a4_fire_chroma_palette,
                                               picoled_suite_main_test_a4_fire_chroma_palette);
}