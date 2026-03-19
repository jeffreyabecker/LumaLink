#include <array>
#include <cstdio>

#include "../support/include/ConsolidatedNativeSuite.h"

int run_test_a1_hardware_manager_resources();
int run_test_a2_catalog_message_phase_f();
int run_test_a2_configuration_manager_defaults();
int run_test_a2_configuration_manager_roundtrip();
int run_test_a2_json_message_dispatcher();
int run_test_a2_message_bus();
int run_test_a2_message_registry();
int run_test_a2_preset_message_phase_f();
int run_test_a2_preset_value_store();
int run_test_a2_rendering_message_phase_f();
int run_test_a2_system_message_phase_f();
int run_test_a3_output_factory();
int run_test_a5_palette_manager();
int run_test_a6_serial_stream_framer();
int run_test_a8_logger();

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
    static constexpr std::array<SuiteRunner, 15> Suites = {{{"test_a1_hardware_manager_resources",
                                                              run_test_a1_hardware_manager_resources},
                                                             {"test_a2_catalog_message_phase_f",
                                                              run_test_a2_catalog_message_phase_f},
                                                             {"test_a2_configuration_manager_defaults",
                                                              run_test_a2_configuration_manager_defaults},
                                                             {"test_a2_configuration_manager_roundtrip",
                                                              run_test_a2_configuration_manager_roundtrip},
                                                             {"test_a2_json_message_dispatcher",
                                                              run_test_a2_json_message_dispatcher},
                                                             {"test_a2_message_bus", run_test_a2_message_bus},
                                                             {"test_a2_message_registry",
                                                              run_test_a2_message_registry},
                                                             {"test_a2_preset_message_phase_f",
                                                              run_test_a2_preset_message_phase_f},
                                                             {"test_a2_preset_value_store",
                                                              run_test_a2_preset_value_store},
                                                             {"test_a2_rendering_message_phase_f",
                                                              run_test_a2_rendering_message_phase_f},
                                                             {"test_a2_system_message_phase_f",
                                                              run_test_a2_system_message_phase_f},
                                                             {"test_a3_output_factory", run_test_a3_output_factory},
                                                             {"test_a5_palette_manager", run_test_a5_palette_manager},
                                                             {"test_a6_serial_stream_framer",
                                                              run_test_a6_serial_stream_framer},
                                                             {"test_a8_logger", run_test_a8_logger}}};

    int failureCount = 0;
    for (const SuiteRunner& suite : Suites)
    {
        std::printf("\n[consolidated] %s\n", suite.name);
        failureCount += suite.run();
    }

    return failureCount;
}