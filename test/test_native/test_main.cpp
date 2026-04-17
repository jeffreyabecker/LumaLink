#include <array>
#include <cstdio>
#include <string_view>

#include "../support/include/TimeTestSupport.h"
#include "NativeTestRegistry.h"
#include "LumaLinkBuild.h"

#if LUMALINK_ENTRY_NATIVE_TESTS && defined(UNIT_TEST)

#include "../support/include/ConsolidatedNativeSuite.h"

namespace
{

constexpr std::array<std::string_view, 15> IgnoredSuites = {
    "test_a4_palette_sampling",
    "test_a4_render_pipeline",
    "test_a5_scene_application",
    "test_a4_fill_effect",
    "test_a4_flicker_overlay",
    "test_a4_intensity_in_space_overlay",
    "test_a4_intensity_in_time_overlay",
    "test_a4_rate_fixed_point",
    "test_a4_sparkle_overlay",
    "test_a4_sweep_effect",
    "test_a4_wipe_effect",
    "test_a5_sample_options_spec",
    "test_a5_app_runtime_startup",
    "test_a4_colorloop_effect",
    "test_a4_complement_overlay",
};

bool shouldIgnoreSuite(const std::string_view suiteName)
{
    for (const std::string_view ignoredSuite : IgnoredSuites)
    {
        if (ignoredSuite == suiteName)
        {
            return true;
        }
    }

    return false;
}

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
    int failureCount = 0;
    for (const lumalink::test::SuiteRunner& suite : lumalink::test::RegisteredSuites)
    {
        if (shouldIgnoreSuite(suite.name))
        {
            std::printf("\n[consolidated] %s:SKIPPED\n", suite.name);
            continue;
        }

        std::printf("\n[consolidated] %s\n", suite.name);
        failureCount += suite.run();
    }

    return failureCount;
}

#endif