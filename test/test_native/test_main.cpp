#include <array>
#include <cstdio>

#include "../support/include/TimeTestSupport.h"
#include "LumaLinkBuild.h"

#if LUMALINK_ENTRY_NATIVE_TESTS && defined(UNIT_TEST)

#include "../support/include/ConsolidatedNativeSuite.h"

int run_test_a1_hardware_manager_resources();
int run_test_a2_configuration_manager_defaults();
int run_test_a2_configuration_manager_roundtrip();
int run_test_a2_preset_value_store();
int run_test_a3_output_factory();
int run_test_a3_phase1_json_specs();
int run_test_a3_phase2_json_specs();
int run_test_a3_phase3_json_specs();
int run_test_a3_phase4_scene_json_specs();
int run_test_a3_phase5_rendering_json_specs();
int run_test_a3_phase6a_stream_json_specs();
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
int run_test_a4_rate_fixed_point();
int run_test_a4_fixedq();
int run_test_a4_render_command_queue();
int run_test_a4_tasks();
int run_test_a4_render_pipeline();
int run_test_a4_sparkle_overlay();
int run_test_a4_sweep_effect();
int run_test_a4_waveform_engine();
int run_test_a4_wipe_effect();
int run_test_a5_palette_manager();
int run_test_a5_app_runtime_startup();
int run_test_a5_scene_expression();
int run_test_a5_scene_application();
int run_test_a5_scene_manager();
int run_test_a8_logger();
int run_test_a9_http_rendering();
int run_test_a9_http_non_rendering();

namespace
{

struct SuiteRunner
{
    const char* name;
    int (*run)();
};

} // namespace

extern "C" void setUp()
{
    if (lumalink::test::ActiveSetUpHook != nullptr)
    {
        lumalink::test::ActiveSetUpHook();
    }
}

extern "C" void tearDown()
{
    if (lumalink::test::ActiveTearDownHook != nullptr)
    {
        lumalink::test::ActiveTearDownHook();
    }
}

int main(int, char**)
{
    static constexpr std::array<SuiteRunner, 38> Suites = {
        {{"test_a1_hardware_manager_resources", run_test_a1_hardware_manager_resources},
         {"test_a2_configuration_manager_defaults", run_test_a2_configuration_manager_defaults},
         {"test_a2_configuration_manager_roundtrip", run_test_a2_configuration_manager_roundtrip},
         {"test_a2_preset_value_store", run_test_a2_preset_value_store},
         {"test_a3_output_factory", run_test_a3_output_factory},
         {"test_a3_phase1_json_specs", run_test_a3_phase1_json_specs},
         {"test_a3_phase2_json_specs", run_test_a3_phase2_json_specs},
         {"test_a3_phase3_json_specs", run_test_a3_phase3_json_specs},
         {"test_a3_phase4_scene_json_specs", run_test_a3_phase4_scene_json_specs},
         {"test_a3_phase5_rendering_json_specs", run_test_a3_phase5_rendering_json_specs},
         {"test_a3_phase6a_stream_json_specs", run_test_a3_phase6a_stream_json_specs},
         {"test_a4_colorloop_effect", run_test_a4_colorloop_effect},
         {"test_a4_complement_overlay", run_test_a4_complement_overlay},
         {"test_a4_effect_manager", run_test_a4_effect_manager},
         {"test_a4_fill_effect", run_test_a4_fill_effect},
         {"test_a4_fire_chroma_palette", run_test_a4_fire_chroma_palette},
         {"test_a4_flicker_overlay", run_test_a4_flicker_overlay},
         {"test_a4_intensity_in_space_overlay", run_test_a4_intensity_in_space_overlay},
         {"test_a4_intensity_in_time_overlay", run_test_a4_intensity_in_time_overlay},
         {"test_a4_palette_config_phase_a", run_test_a4_palette_config_phase_a},
         {"test_a4_palette_sampling", run_test_a4_palette_sampling},
         {"test_a4_rate_fixed_point", run_test_a4_rate_fixed_point},
         {"test_a4_fixedq", run_test_a4_fixedq},
         {"test_a4_render_command_queue", run_test_a4_render_command_queue},
         {"test_a4_tasks", run_test_a4_tasks},
         {"test_a4_render_pipeline", run_test_a4_render_pipeline},
         {"test_a4_sparkle_overlay", run_test_a4_sparkle_overlay},
         {"test_a4_sweep_effect", run_test_a4_sweep_effect},
         {"test_a4_waveform_engine", run_test_a4_waveform_engine},
         {"test_a4_wipe_effect", run_test_a4_wipe_effect},
         {"test_a5_palette_manager", run_test_a5_palette_manager},
         {"test_a5_app_runtime_startup", run_test_a5_app_runtime_startup},
         {"test_a5_scene_expression", run_test_a5_scene_expression},
         {"test_a5_scene_application", run_test_a5_scene_application},
         {"test_a5_scene_manager", run_test_a5_scene_manager},
         {"test_a8_logger", run_test_a8_logger},
         {"test_a9_http_rendering", run_test_a9_http_rendering},
         {"test_a9_http_non_rendering", run_test_a9_http_non_rendering}}};

    int failureCount = 0;
    for (const SuiteRunner& suite : Suites)
    {
        std::printf("\n[consolidated] %s\n", suite.name);
        failureCount += suite.run();
    }

    return failureCount;
}

#endif