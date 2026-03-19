#include <array>
#include <cstdio>

#include "../support/include/ConsolidatedNativeSuite.h"

int run_test_a4_colorloop_effect();
int run_test_a4_complement_overlay();
int run_test_a4_effect_manager();
int run_test_a4_fill_effect();
int run_test_a4_fire_chroma_palette();
int run_test_a4_flicker_overlay();
int run_test_a4_intensity_in_space_overlay();
int run_test_a4_intensity_in_time_overlay();
int run_test_a4_palette_config_phase_a();
int run_test_a4_palette_sampling();
int run_test_a4_render_pipeline();
int run_test_a4_sparkle_overlay();
int run_test_a4_sweep_effect();
int run_test_a4_waveform_engine();
int run_test_a4_wipe_effect();

namespace
{

PicoLED::Test::UnityHook activeSetUpHook = nullptr;
PicoLED::Test::UnityHook activeTearDownHook = nullptr;

struct SuiteRunner
{
    const char* name;
    int (*run)();
};

} // namespace

namespace PicoLED::Test
{

void setActiveUnityHooks(UnityHook setUpHook, UnityHook tearDownHook)
{
    activeSetUpHook = setUpHook;
    activeTearDownHook = tearDownHook;
}

} // namespace PicoLED::Test

extern "C" void setUp()
{
    if (activeSetUpHook != nullptr)
    {
        activeSetUpHook();
    }
}

extern "C" void tearDown()
{
    if (activeTearDownHook != nullptr)
    {
        activeTearDownHook();
    }
}

int main(int, char**)
{
    static constexpr std::array<SuiteRunner, 15> Suites = {{{"test_a4_colorloop_effect",
                                                              run_test_a4_colorloop_effect},
                                                             {"test_a4_complement_overlay",
                                                              run_test_a4_complement_overlay},
                                                             {"test_a4_effect_manager", run_test_a4_effect_manager},
                                                             {"test_a4_fill_effect", run_test_a4_fill_effect},
                                                             {"test_a4_fire_chroma_palette",
                                                              run_test_a4_fire_chroma_palette},
                                                             {"test_a4_flicker_overlay", run_test_a4_flicker_overlay},
                                                             {"test_a4_intensity_in_space_overlay",
                                                              run_test_a4_intensity_in_space_overlay},
                                                             {"test_a4_intensity_in_time_overlay",
                                                              run_test_a4_intensity_in_time_overlay},
                                                             {"test_a4_palette_config_phase_a",
                                                              run_test_a4_palette_config_phase_a},
                                                             {"test_a4_palette_sampling", run_test_a4_palette_sampling},
                                                             {"test_a4_render_pipeline", run_test_a4_render_pipeline},
                                                             {"test_a4_sparkle_overlay", run_test_a4_sparkle_overlay},
                                                             {"test_a4_sweep_effect", run_test_a4_sweep_effect},
                                                             {"test_a4_waveform_engine", run_test_a4_waveform_engine},
                                                             {"test_a4_wipe_effect", run_test_a4_wipe_effect}}};

    int failureCount = 0;
    for (const SuiteRunner& suite : Suites)
    {
        std::printf("\n[consolidated] %s\n", suite.name);
        failureCount += suite.run();
    }

    return failureCount;
}