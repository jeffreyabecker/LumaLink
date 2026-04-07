#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "HostFsFixture.h"

using LumaLink::ConfigurationManager;
using LumaLink::HardwareClaimRequest;
using LumaLink::HardwareManager;
using LumaLink::HardwareOwner;
using LumaLink::HardwareResourceType;
using LumaLink::Test::HostFsFixture;

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_hardware_manager_exposes_platform_resource_inventory()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.ready());
    TEST_ASSERT_GREATER_THAN_UINT32(0, hardwareManager.resourcePools().size());
    TEST_ASSERT_EQUAL(HardwareResourceType::GpioPin, hardwareManager.resourcePools().front().type);
    TEST_ASSERT_EQUAL(LumaLink::GpioPinCount, hardwareManager.resourcePools().front().totalCount);
    TEST_ASSERT_EQUAL(LumaLink::GpioPinCount, hardwareManager.totalCount(HardwareResourceType::GpioPin));
    TEST_ASSERT_EQUAL_UINT32(0, hardwareManager.allocatedCount(HardwareResourceType::GpioPin));
    TEST_ASSERT_EQUAL(LumaLink::GpioPinCount, hardwareManager.availableCount(HardwareResourceType::GpioPin));
}

void test_hardware_manager_prevents_conflicting_claims()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::GpioPin,
        .index = 2,
        .owner = HardwareOwner::OutputInstance,
        .ownerKey = "output.primary",
        .purpose = "ws2812-data",
    }));

    TEST_ASSERT_FALSE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::GpioPin,
        .index = 2,
        .owner = HardwareOwner::ModuleInstance,
        .ownerKey = "buttons",
        .purpose = "button-input",
    }));

    TEST_ASSERT_TRUE(hardwareManager.isAllocated(HardwareResourceType::GpioPin, 2));
    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.allocations().size());
    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.allocatedCount(HardwareResourceType::GpioPin));
    TEST_ASSERT_EQUAL(LumaLink::GpioPinCount - 1, hardwareManager.availableCount(HardwareResourceType::GpioPin));
}

void test_hardware_manager_releases_by_owner()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::GpioPin,
        .index = 3,
        .owner = HardwareOwner::ModuleInstance,
        .ownerKey = "buttons",
        .purpose = "button-a",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::PioStateMachine,
        .index = 1,
        .owner = HardwareOwner::OutputInstance,
        .ownerKey = "output.primary",
        .purpose = "ws2812-transport",
    }));

    TEST_ASSERT_FALSE(
        hardwareManager.release(HardwareResourceType::GpioPin, 3, HardwareOwner::ModuleInstance, "other"));
    TEST_ASSERT_TRUE(
        hardwareManager.release(HardwareResourceType::GpioPin, 3, HardwareOwner::ModuleInstance, "buttons"));
    TEST_ASSERT_FALSE(hardwareManager.isAllocated(HardwareResourceType::GpioPin, 3));
    TEST_ASSERT_TRUE(hardwareManager.isAllocated(HardwareResourceType::PioStateMachine, 1));

    hardwareManager.releaseAll(HardwareOwner::OutputInstance, "output.primary");
    TEST_ASSERT_EQUAL_UINT32(0, hardwareManager.allocations().size());
}

void test_hardware_manager_can_query_allocations_for_specific_owner()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::GpioPin,
        .index = 5,
        .owner = HardwareOwner::ModuleInstance,
        .ownerKey = "buttons",
        .purpose = "button-a",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::GpioPin,
        .index = 6,
        .owner = HardwareOwner::ModuleInstance,
        .ownerKey = "buttons",
        .purpose = "button-b",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .type = HardwareResourceType::PioStateMachine,
        .index = 0,
        .owner = HardwareOwner::OutputInstance,
        .ownerKey = "output.primary",
        .purpose = "transport",
    }));

    std::array<LumaLink::HardwareAllocation, 4> ownerAllocations{};
    const std::size_t copiedCount = hardwareManager.allocationsFor(
        HardwareOwner::ModuleInstance, "buttons", std::span<LumaLink::HardwareAllocation>(ownerAllocations));

    TEST_ASSERT_EQUAL_UINT32(2, hardwareManager.allocationCountFor(HardwareOwner::ModuleInstance, "buttons"));
    TEST_ASSERT_EQUAL_UINT32(2, copiedCount);
    TEST_ASSERT_EQUAL(HardwareResourceType::GpioPin, ownerAllocations[0].type);
    TEST_ASSERT_EQUAL(HardwareResourceType::GpioPin, ownerAllocations[1].type);
    TEST_ASSERT_EQUAL_STRING("buttons", ownerAllocations[0].ownerKey.data());
    TEST_ASSERT_EQUAL_STRING("buttons", ownerAllocations[1].ownerKey.data());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_hardware_manager_exposes_platform_resource_inventory);
    RUN_TEST(test_hardware_manager_prevents_conflicting_claims);
    RUN_TEST(test_hardware_manager_releases_by_owner);
    RUN_TEST(test_hardware_manager_can_query_allocations_for_specific_owner);
    return UNITY_END();
}

int run_test_a1_hardware_manager_resources()
{
    return LumaLink::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}