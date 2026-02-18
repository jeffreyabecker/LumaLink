#include <unity.h>

void setUp()
{
}

void tearDown()
{
}

void test_true_is_true()
{
    TEST_ASSERT_TRUE(true);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_true_is_true);
    return UNITY_END();
}
