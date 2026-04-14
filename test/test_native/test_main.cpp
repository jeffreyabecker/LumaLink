#include <array>
#include <cstdio>

#include "../support/include/TimeTestSupport.h"
#include "NativeTestRegistry.h"
#include "LumaLinkBuild.h"

#if LUMALINK_ENTRY_NATIVE_TESTS && defined(UNIT_TEST)

#include "../support/include/ConsolidatedNativeSuite.h"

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
        std::printf("\n[consolidated] %s\n", suite.name);
        failureCount += suite.run();
    }

    return failureCount;
}

#endif