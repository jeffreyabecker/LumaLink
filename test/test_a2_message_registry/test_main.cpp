#include <string>
#include <vector>

#include <unity.h>

#include "msgbus/OwnedMessageRegistry.h"

namespace
{

class TestHandlerBase
{
  public:
    virtual ~TestHandlerBase() = default;
};

class BrightnessHandler : public TestHandlerBase
{
};

class PowerHandler : public TestHandlerBase
{
};

void test_owned_message_registry_rejects_duplicate_message_ids()
{
    PicoLED::OwnedMessageRegistry<TestHandlerBase> registry;
    BrightnessHandler firstHandler;
    BrightnessHandler secondHandler;

    TEST_ASSERT_TRUE(registry.registerHandler("message.set-brightness", "rendering", firstHandler));
    TEST_ASSERT_FALSE(registry.registerHandler("message.set-brightness", "other", secondHandler));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(registry.handlerCount()));
}

void test_owned_message_registry_unregister_owner_removes_all_matching_handlers()
{
    PicoLED::OwnedMessageRegistry<TestHandlerBase> registry;
    BrightnessHandler brightnessHandler;
    PowerHandler powerHandler;

    TEST_ASSERT_TRUE(registry.registerHandler("message.set-brightness", "rendering", brightnessHandler));
    TEST_ASSERT_TRUE(registry.registerHandler("message.toggle-power", "rendering", powerHandler));

    registry.unregisterOwner("rendering");

    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(registry.handlerCount()));
    TEST_ASSERT_NULL(registry.find("message.set-brightness"));
    TEST_ASSERT_NULL(registry.find("message.toggle-power"));
}

void test_owned_message_registry_returns_sorted_message_ids_for_owner()
{
    PicoLED::OwnedMessageRegistry<TestHandlerBase> registry;
    BrightnessHandler brightnessHandler;
    PowerHandler powerHandler;

    TEST_ASSERT_TRUE(registry.registerHandler("message.toggle-power", "rendering", powerHandler));
    TEST_ASSERT_TRUE(registry.registerHandler("message.set-brightness", "rendering", brightnessHandler));

    const std::vector<std::string> ids = registry.registeredMessageIdsForOwner("rendering");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(ids.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", ids[0].c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", ids[1].c_str());
}

void test_owned_message_registry_find_supports_const_and_mutable_lookup()
{
    PicoLED::OwnedMessageRegistry<TestHandlerBase> registry;
    BrightnessHandler brightnessHandler;

    TEST_ASSERT_TRUE(registry.registerHandler("message.set-brightness", "rendering", brightnessHandler));

    TestHandlerBase* mutableHandler = registry.find("message.set-brightness");
    const PicoLED::OwnedMessageRegistry<TestHandlerBase>& constRegistry = registry;
    const TestHandlerBase* constHandler = constRegistry.find("message.set-brightness");

    TEST_ASSERT_NOT_NULL(mutableHandler);
    TEST_ASSERT_NOT_NULL(constHandler);
    TEST_ASSERT_EQUAL_PTR(mutableHandler, constHandler);
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_owned_message_registry_rejects_duplicate_message_ids);
    RUN_TEST(test_owned_message_registry_unregister_owner_removes_all_matching_handlers);
    RUN_TEST(test_owned_message_registry_returns_sorted_message_ids_for_owner);
    RUN_TEST(test_owned_message_registry_find_supports_const_and_mutable_lookup);
    return UNITY_END();
}