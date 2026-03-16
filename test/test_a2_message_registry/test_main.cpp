#include <string>
#include <vector>

#include <unity.h>

#include "msgbus/OwnedMessageRegistry.h"

namespace
{

struct TestRegistration
{
    std::string_view messageId;
    std::string_view owner;
    int value = 0;
};

void test_owned_message_registry_rejects_duplicate_message_ids()
{
    PicoLED::OwnedMessageRegistry<TestRegistration> registry;

    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.set-brightness",
        .owner = "rendering",
        .value = 1,
    }));
    TEST_ASSERT_FALSE(registry.registerHandler(TestRegistration{
        .messageId = "message.set-brightness",
        .owner = "other",
        .value = 2,
    }));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(registry.handlerCount()));
}

void test_owned_message_registry_unregister_owner_removes_all_matching_handlers()
{
    PicoLED::OwnedMessageRegistry<TestRegistration> registry;

    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.set-brightness",
        .owner = "rendering",
        .value = 1,
    }));
    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.toggle-power",
        .owner = "rendering",
        .value = 2,
    }));

    registry.unregisterOwner("rendering");

    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(registry.handlerCount()));
    TEST_ASSERT_NULL(registry.findRegistration("message.set-brightness"));
    TEST_ASSERT_NULL(registry.findRegistration("message.toggle-power"));
}

void test_owned_message_registry_returns_sorted_message_ids_for_owner()
{
    PicoLED::OwnedMessageRegistry<TestRegistration> registry;

    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.toggle-power",
        .owner = "rendering",
        .value = 2,
    }));
    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.set-brightness",
        .owner = "rendering",
        .value = 1,
    }));

    const std::vector<std::string> ids = registry.registeredMessageIdsForOwner("rendering");

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(ids.size()));
    TEST_ASSERT_EQUAL_STRING("message.set-brightness", ids[0].c_str());
    TEST_ASSERT_EQUAL_STRING("message.toggle-power", ids[1].c_str());
}

void test_owned_message_registry_find_supports_const_and_mutable_lookup()
{
    PicoLED::OwnedMessageRegistry<TestRegistration> registry;

    TEST_ASSERT_TRUE(registry.registerHandler(TestRegistration{
        .messageId = "message.set-brightness",
        .owner = "rendering",
        .value = 7,
    }));

    TestRegistration* mutableRegistration = registry.findRegistration("message.set-brightness");
    const PicoLED::OwnedMessageRegistry<TestRegistration>& constRegistry = registry;
    const TestRegistration* constRegistration = constRegistry.findRegistration("message.set-brightness");

    TEST_ASSERT_NOT_NULL(mutableRegistration);
    TEST_ASSERT_NOT_NULL(constRegistration);
    TEST_ASSERT_EQUAL_PTR(mutableRegistration, constRegistration);
    TEST_ASSERT_EQUAL(7, mutableRegistration->value);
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