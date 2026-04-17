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

constexpr std::array<std::string_view, 2> IgnoredSuites = {
    "test_a4_palette_sampling",
    "test_a4_render_pipeline",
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