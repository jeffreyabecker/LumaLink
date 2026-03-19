#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::Test::HostFsFixture;

extern void setUp();
extern void tearDown();

void setUp()
{
}

void tearDown()
{
}

void test_native_smoke_can_initialize_config_manager()
{
    HostFsFixture fixture;
    ConfigurationManager manager(fixture.filesystem(), "/config");

    TEST_ASSERT_TRUE(manager.begin());
    TEST_ASSERT_TRUE(std::filesystem::exists(fixture.rootPath() / "config"));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_native_smoke_can_initialize_config_manager);
    return UNITY_END();
}