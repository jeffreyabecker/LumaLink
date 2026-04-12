#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "HostFsFixture.h"

using lumalink::ConfigurationManager;
using lumalink::HardwareClaimRequest;
using lumalink::HardwareManager;
using lumalink::test::HostFsFixture;

namespace
{

void registerTestPools(HardwareManager& hardwareManager)
{
    TEST_ASSERT_TRUE(hardwareManager.registerPool(
        lumalink::HardwareResourcePool{"gpioPin", lumalink::GpioPinCount, 0, lumalink::GpioPinCount, true}));
    TEST_ASSERT_TRUE(hardwareManager.registerPool(lumalink::HardwareResourcePool{
        "pioStateMachine", lumalink::PioStateMachineCount, 0, lumalink::PioStateMachineCount, true}));
}

} // namespace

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
    HardwareManager hardwareManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    registerTestPools(hardwareManager);
    TEST_ASSERT_TRUE(hardwareManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.ready());
    TEST_ASSERT_GREATER_THAN_UINT32(0, hardwareManager.resourcePools().size());
    TEST_ASSERT_EQUAL_STRING("gpioPin", hardwareManager.resourcePools().front().resourceType.c_str());
    TEST_ASSERT_EQUAL(lumalink::GpioPinCount, hardwareManager.resourcePools().front().totalCount);
    TEST_ASSERT_EQUAL_UINT32(0, hardwareManager.resourcePools().front().allocatedCount);
    TEST_ASSERT_EQUAL_UINT32(lumalink::GpioPinCount, hardwareManager.resourcePools().front().availableCount);
    TEST_ASSERT_EQUAL(lumalink::GpioPinCount, hardwareManager.totalCount("gpioPin"));
    TEST_ASSERT_EQUAL_UINT32(0, hardwareManager.allocatedCount("gpioPin"));
    TEST_ASSERT_EQUAL(lumalink::GpioPinCount, hardwareManager.availableCount("gpioPin"));
}

void test_hardware_manager_prevents_conflicting_claims()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    registerTestPools(hardwareManager);
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "gpioPin",
        .index = 2,
        .owner = "outputInstance",
        .ownerKey = "output.primary",
        .purpose = "ws2812-data",
    }));

    TEST_ASSERT_FALSE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "gpioPin",
        .index = 2,
        .owner = "moduleInstance",
        .ownerKey = "buttons",
        .purpose = "button-input",
    }));

    TEST_ASSERT_TRUE(hardwareManager.isAllocated("gpioPin", 2));
    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.allocations().size());
    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.resourcePools().front().allocatedCount);
    TEST_ASSERT_EQUAL_UINT32(lumalink::GpioPinCount - 1, hardwareManager.resourcePools().front().availableCount);
    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.allocatedCount("gpioPin"));
    TEST_ASSERT_EQUAL(lumalink::GpioPinCount - 1, hardwareManager.availableCount("gpioPin"));
}

void test_hardware_manager_releases_by_owner()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    registerTestPools(hardwareManager);
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "gpioPin",
        .index = 3,
        .owner = "moduleInstance",
        .ownerKey = "buttons",
        .purpose = "button-a",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "pioStateMachine",
        .index = 1,
        .owner = "outputInstance",
        .ownerKey = "output.primary",
        .purpose = "ws2812-transport",
    }));

    TEST_ASSERT_FALSE(hardwareManager.release("gpioPin", 3, "moduleInstance", "other"));
    TEST_ASSERT_TRUE(hardwareManager.release("gpioPin", 3, "moduleInstance", "buttons"));
    TEST_ASSERT_FALSE(hardwareManager.isAllocated("gpioPin", 3));
    TEST_ASSERT_TRUE(hardwareManager.isAllocated("pioStateMachine", 1));

    hardwareManager.releaseAll("outputInstance", "output.primary");
    TEST_ASSERT_EQUAL_UINT32(0, hardwareManager.allocations().size());
}

void test_hardware_manager_can_query_allocations_for_specific_owner()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager;

    TEST_ASSERT_TRUE(configurationManager.begin());
    registerTestPools(hardwareManager);
    TEST_ASSERT_TRUE(hardwareManager.begin());

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "gpioPin",
        .index = 5,
        .owner = "moduleInstance",
        .ownerKey = "buttons",
        .purpose = "button-a",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "gpioPin",
        .index = 6,
        .owner = "moduleInstance",
        .ownerKey = "buttons",
        .purpose = "button-b",
    }));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "pioStateMachine",
        .index = 0,
        .owner = "outputInstance",
        .ownerKey = "output.primary",
        .purpose = "transport",
    }));

    std::array<lumalink::HardwareAllocation, 4> ownerAllocations{};
    const std::size_t copiedCount = hardwareManager.allocationsFor(
        "moduleInstance", "buttons", std::span<lumalink::HardwareAllocation>(ownerAllocations));

    TEST_ASSERT_EQUAL_UINT32(2, hardwareManager.allocationCountFor("moduleInstance", "buttons"));
    TEST_ASSERT_EQUAL_UINT32(2, copiedCount);
    TEST_ASSERT_EQUAL_STRING("gpioPin", ownerAllocations[0].resourceType.c_str());
    TEST_ASSERT_EQUAL_STRING("gpioPin", ownerAllocations[1].resourceType.c_str());
    TEST_ASSERT_EQUAL_STRING("buttons", ownerAllocations[0].ownerKey.data());
    TEST_ASSERT_EQUAL_STRING("buttons", ownerAllocations[1].ownerKey.data());
    TEST_ASSERT_EQUAL_STRING("moduleInstance", ownerAllocations[0].owner.c_str());
}

void test_hardware_manager_can_register_additional_pool_types()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    HardwareManager hardwareManager;

    registerTestPools(hardwareManager);
    TEST_ASSERT_TRUE(hardwareManager.registerPool(lumalink::HardwareResourcePool{
        .resourceType = "adcChannel",
        .totalCount = 4,
        .allocatedCount = 0,
        .availableCount = 0,
        .individuallyAddressable = true,
    }));
    TEST_ASSERT_FALSE(hardwareManager.registerPool(lumalink::HardwareResourcePool{
        .resourceType = "adcChannel",
        .totalCount = 4,
        .allocatedCount = 0,
        .availableCount = 0,
        .individuallyAddressable = true,
    }));

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(hardwareManager.begin());
    TEST_ASSERT_EQUAL_UINT32(4, hardwareManager.totalCount("adcChannel"));
    TEST_ASSERT_EQUAL_UINT32(4, hardwareManager.availableCount("adcChannel"));

    TEST_ASSERT_TRUE(hardwareManager.allocate(HardwareClaimRequest{
        .resourceType = "adcChannel",
        .index = 1,
        .owner = "sensorModule",
        .ownerKey = "ambient",
        .purpose = "analog-input",
    }));

    TEST_ASSERT_EQUAL_UINT32(1, hardwareManager.allocatedCount("adcChannel"));
    TEST_ASSERT_EQUAL_UINT32(3, hardwareManager.availableCount("adcChannel"));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_hardware_manager_exposes_platform_resource_inventory);
    RUN_TEST(test_hardware_manager_prevents_conflicting_claims);
    RUN_TEST(test_hardware_manager_releases_by_owner);
    RUN_TEST(test_hardware_manager_can_query_allocations_for_specific_owner);
    RUN_TEST(test_hardware_manager_can_register_additional_pool_types);
    return UNITY_END();
}

int run_test_a1_hardware_manager_resources()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}