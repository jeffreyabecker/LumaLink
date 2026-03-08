#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::KernelPhase;
using PicoLED::StartupIssue;
using PicoLED::Test::HostFsFixture;

void setUp()
{
}

void tearDown()
{
}

void test_kernel_reaches_running_phase_through_ordered_lifecycle()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    Kernel kernel(configurationManager, hardwareManager);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_EQUAL(KernelPhase::Configuring, kernel.phase());
    TEST_ASSERT_TRUE(configurationManager.ready());

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_EQUAL(KernelPhase::SettingUp, kernel.phase());
    TEST_ASSERT_TRUE(hardwareManager.ready());

    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_EQUAL(KernelPhase::Running, kernel.phase());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_EQUAL_UINT32(0, kernel.startupIssues().size());
}

void test_kernel_rejects_invalid_lifecycle_transition_with_stable_code()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    Kernel kernel(configurationManager, hardwareManager);

    TEST_ASSERT_FALSE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());
    TEST_ASSERT_EQUAL_STRING("KERNEL_INVALID_PHASE_TRANSITION", kernel.startupIssues().front().code.data());
}

void test_kernel_reports_config_load_failure_with_stable_code()
{
    FS filesystem;
    ConfigurationManager configurationManager(filesystem, "/config");
    HardwareManager hardwareManager(configurationManager);
    Kernel kernel(configurationManager, hardwareManager);

    TEST_ASSERT_FALSE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());

    const StartupIssue& issue = kernel.startupIssues().front();
    TEST_ASSERT_EQUAL_STRING("config", issue.subsystem.data());
    TEST_ASSERT_EQUAL_STRING("CFG_LOAD_FAILED", issue.code.data());
    TEST_ASSERT_TRUE(issue.isCritical);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_kernel_reaches_running_phase_through_ordered_lifecycle);
    RUN_TEST(test_kernel_rejects_invalid_lifecycle_transition_with_stable_code);
    RUN_TEST(test_kernel_reports_config_load_failure_with_stable_code);
    return UNITY_END();
}