#include "../support/include/ConsolidatedNativeSuite.h"

#include <optional>
#include <string>
#include <vector>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PresetValueStore.h"

using lumalink::ConfigurationManager;
using lumalink::PresetValueStore;
using lumalink::test::HostFsFixture;

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_preset_value_store_roundtrips_hierarchical_json_payloads()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configurationManager.begin());
    PresetValueStore store(configurationManager);

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(store.setValue("rooms/living/movie-night", R"json({"scene":"movie-night","brightness":24})json"));

    const std::optional<std::string> storedValue = store.getValue("rooms/living/movie-night");
    TEST_ASSERT_TRUE(storedValue.has_value());
    TEST_ASSERT_EQUAL_STRING(R"json({"scene":"movie-night","brightness":24})json", storedValue->c_str());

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

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_FALSE(store.setValue("rooms//movie-night", R"json({})json"));
    TEST_ASSERT_FALSE(store.setValue("../movie-night", R"json({})json"));
    TEST_ASSERT_TRUE(store.keys().empty());
}

void test_preset_value_store_remove_keeps_missing_delete_idempotent()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    TEST_ASSERT_TRUE(configurationManager.begin());
    PresetValueStore store(configurationManager);

    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(store.setValue("lab/workbench-test", R"json({"mode":"test"})json"));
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