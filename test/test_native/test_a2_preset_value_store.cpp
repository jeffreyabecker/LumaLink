#include "../support/include/ConsolidatedNativeSuite.h"

#include <optional>
#include <string>
#include <vector>

#include <unity.h>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/PresetValueStore.h"

using PicoLED::ConfigurationManager;
using PicoLED::PresetValueStore;
using PicoLED::Test::HostFsFixture;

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
    PresetValueStore store(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(
        store.setValueJson("rooms/living/movie-night", R"json({"scene":"movie-night","brightness":24})json"));

    const std::optional<std::string> storedValue = store.getValueJson("rooms/living/movie-night");
    TEST_ASSERT_TRUE(storedValue.has_value());
    TEST_ASSERT_EQUAL_STRING(R"json({"scene":"movie-night","brightness":24})json", storedValue->c_str());

    const std::vector<std::string> keys = store.keys();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(keys.size()));
    TEST_ASSERT_EQUAL_STRING("rooms/living/movie-night", keys[0].c_str());
    TEST_ASSERT_EQUAL_UINT32(1, store.stateVersion());
}

void test_preset_value_store_rejects_invalid_keys()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PresetValueStore store(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_FALSE(store.setValueJson("rooms//movie-night", R"json({})json"));
    TEST_ASSERT_FALSE(store.setValueJson("../movie-night", R"json({})json"));
    TEST_ASSERT_TRUE(store.keys().empty());
}

void test_preset_value_store_remove_keeps_missing_delete_idempotent()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    PresetValueStore store(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(store.begin());
    TEST_ASSERT_TRUE(store.setValueJson("lab/workbench-test", R"json({"mode":"test"})json"));
    TEST_ASSERT_TRUE(store.removeValue("lab/workbench-test"));
    TEST_ASSERT_TRUE(store.removeValue("lab/workbench-test"));
    TEST_ASSERT_FALSE(store.getValueJson("lab/workbench-test").has_value());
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
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}