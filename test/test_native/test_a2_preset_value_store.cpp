#include "../support/include/ConsolidatedNativeSuite.h"

#include <optional>
#include <cstdint>
#include <string>
#include <vector>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "modules/presets/firmware/PresetValueStore.h"

using lumalink::ConfigurationManager;
using lumalink::PresetValueStore;
using lumalink::test::HostFsFixture;

static void localSetUp()
{
}

static void localTearDown()
{
}

 static std::vector<uint8_t> bytes(std::initializer_list<uint8_t> values)
{
    return std::vector<uint8_t>(values);
}

void test_preset_value_store_roundtrips_hierarchical_json_payloads()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configurationManager.begin());
    PresetValueStore store(configurationManager);
    const std::vector<uint8_t> payload =
        bytes({0x82, 0xA5, 's', 'c',  'e', 'n', 'e', 0xAB, 'm', 'o', 'v', 'i', 'e', '-', 'n', 'i',
               'g',  'h',  't', 0xAA, 'b', 'r', 'i', 'g',  'h', 't', 'n', 'e', 's', 's', 24});

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(store.setValue("rooms/living/movie-night", payload));

    const std::optional<std::vector<uint8_t>> storedValue = store.getValue("rooms/living/movie-night");
    TEST_ASSERT_TRUE(storedValue.has_value());
    TEST_ASSERT_EQUAL_UINT32(payload.size(), static_cast<uint32_t>(storedValue->size()));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(payload.data(), storedValue->data(), payload.size());

    const std::vector<std::string> keys = store.keys();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(keys.size()));
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", keys[0].c_str());

    const std::vector<std::string> filteredKeys = store.keys("rooms/living");
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(filteredKeys.size()));
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", filteredKeys[0].c_str());

    const std::vector<std::string> missingPrefixKeys = store.keys("rooms/office");
    TEST_ASSERT_TRUE(missingPrefixKeys.empty());

    TEST_ASSERT_EQUAL_UINT32(1, store.stateVersion());
}

void test_preset_value_store_rejects_invalid_keys()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configurationManager.begin());
    PresetValueStore store(configurationManager);
    const std::vector<uint8_t> payload = bytes({0x80});

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_FALSE(store.setValue("rooms//movie-night", payload));
    TEST_ASSERT_FALSE(store.setValue("../movie-night", payload));
    TEST_ASSERT_TRUE(store.keys().empty());
}

void test_preset_value_store_remove_keeps_missing_delete_idempotent()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configurationManager.begin());
    PresetValueStore store(configurationManager);
    const std::vector<uint8_t> payload = bytes({0x81, 0xA4, 'm', 'o', 'd', 'e', 0xA4, 't', 'e', 's', 't'});

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(store.setValue("lab/workbench-test", payload));
    TEST_ASSERT_TRUE(store.removeValue("lab/workbench-test"));
    TEST_ASSERT_TRUE(store.removeValue("lab/workbench-test"));
    TEST_ASSERT_FALSE(store.getValue("lab/workbench-test").has_value());
    TEST_ASSERT_EQUAL_UINT32(2, store.stateVersion());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_preset_value_store_roundtrips_hierarchical_json_payloads);
    RUN_TEST(test_preset_value_store_rejects_invalid_keys);
    RUN_TEST(test_preset_value_store_remove_keeps_missing_delete_idempotent);
    return UNITY_END();
}

int run_test_a2_preset_value_store()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}