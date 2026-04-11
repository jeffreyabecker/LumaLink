#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include "modules/effects_core/firmware/effects/FixedQ.h"

namespace
{
using namespace lumalink::render::effects_helper;

void test_fixedq_from_integer_and_parts()
{
    using R = FixedQ<27, 5, int32_t>;
    const R r = R::fromInteger(218);
    TEST_ASSERT_EQUAL_INT32(static_cast<int32_t>(218 << 5), r.rawValue());
    TEST_ASSERT_EQUAL_INT32(218, r.integerPart());
}

void test_fixedq_from_float_and_fractional()
{
    using R = FixedQ<27, 5, int32_t>;
    const R r = R::fromFloat(0.5f);
    TEST_ASSERT_EQUAL_INT32(16, r.rawValue()); // 0.5 * 32 = 16
    TEST_ASSERT_EQUAL_INT32(0, r.integerPart());
    TEST_ASSERT_EQUAL_INT32(16, r.fractionalPart());
}

void test_fixedq_magnitude_and_negative()
{
    using R = FixedQ<27, 5, int32_t>;
    const R neg = R::fromInteger(-1);
    TEST_ASSERT_EQUAL_INT64(32LL, neg.magnitude());
}

void test_fixedq_conversion_to_int_and_float()
{
    using R = FixedQ<27, 5, int32_t>;
    const R r = R::fromFloat(1.5f); // raw = 48
    const int32_t asInt = (int32_t)r; // truncates fractional -> 1
    const float asFloat = (float)r;
    TEST_ASSERT_EQUAL_INT32(1, asInt);
    TEST_ASSERT_EQUAL_FLOAT(1.5f, asFloat);
}

void test_fixedq_mul_by_integral_and_truncate()
{
    using R = FixedQ<27, 5, int32_t>;
    const R rate = R::fromFloat(0.5f); // raw=16
    const int32_t ticks = 3;
    const R product = rate * ticks; // raw = 48
    const int32_t offset = (int32_t)product; // 48 >> 5 = 1
    TEST_ASSERT_EQUAL_INT32(1, offset);
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_fixedq_from_integer_and_parts);
    RUN_TEST(test_fixedq_from_float_and_fractional);
    RUN_TEST(test_fixedq_magnitude_and_negative);
    RUN_TEST(test_fixedq_conversion_to_int_and_float);
    RUN_TEST(test_fixedq_mul_by_integral_and_truncate);
    return UNITY_END();
}

int run_test_a4_fixedq()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
