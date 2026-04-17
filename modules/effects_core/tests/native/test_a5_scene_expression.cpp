#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <cmath>
#include <unordered_map>

#include "modules/effects_core/firmware/scenes/SceneExpressionParser.h"

namespace
{

using lumalink::SceneExpressionParser;

bool evaluateExpression(const std::string_view expression, const std::unordered_map<std::string, double>& symbols,
                        double& value)
{
    const auto compiledExpression = SceneExpressionParser::parse(expression);
    if (!compiledExpression.has_value())
    {
        return false;
    }

    const auto result = (*compiledExpression)(
        [&symbols](const std::string_view identifier, double& resolvedValue)
        {
            const auto iterator = symbols.find(std::string(identifier));
            if (iterator == symbols.end())
            {
                return false;
            }

            resolvedValue = iterator->second;
            return true;
        });
    if (!result.has_value())
    {
        return false;
    }

    value = *result;
    return true;
}

void test_scene_expression_parser_accepts_valid_expression()
{
    const auto compiledExpression = SceneExpressionParser::parse("1 + 2 * 3");

    TEST_ASSERT_TRUE(compiledExpression.has_value());

    const auto result = (*compiledExpression)([](std::string_view, double&) { return false; });
    TEST_ASSERT_TRUE(result.has_value());
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 7.0f, static_cast<float>(*result));
}

void test_scene_expression_parser_rejects_invalid_expression()
{
    TEST_ASSERT_FALSE(SceneExpressionParser::parse("1 +").has_value());
    TEST_ASSERT_FALSE(SceneExpressionParser::parse("clamp(1,2)").has_value());
    TEST_ASSERT_FALSE(SceneExpressionParser::parse("(1 + 2").has_value());
}

void test_scene_expression_compiled_expression_honors_precedence()
{
    double value = 0.0;

    TEST_ASSERT_TRUE(evaluateExpression("1 + 2 * 3", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 7.0f, static_cast<float>(value));
}

void test_scene_expression_compiled_expression_honors_parentheses_and_unary_minus()
{
    double value = 0.0;

    TEST_ASSERT_TRUE(evaluateExpression("-(2 + 3) * 4", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, -20.0f, static_cast<float>(value));
}

void test_scene_expression_compiled_expression_resolves_symbols_and_functions()
{
    std::unordered_map<std::string, double> symbols = {{"speed", 3.0}, {"ms_per_tick", 25.0}};

    double phaseRate = 0.0;
    TEST_ASSERT_TRUE(evaluateExpression("clamp(speed * -3800 + 42000, 0, 50000)", symbols, phaseRate));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 30600.0f, static_cast<float>(phaseRate));

    double cycleRate = 0.0;
    TEST_ASSERT_TRUE(evaluateExpression("6000 / ms_per_tick", symbols, cycleRate));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 240.0f, static_cast<float>(cycleRate));
}

void test_scene_expression_compiled_expression_rejects_unknown_symbol_and_divide_by_zero()
{
    double value = 0.0;

    TEST_ASSERT_FALSE(evaluateExpression("missing + 1", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FALSE(evaluateExpression("10 / 0", std::unordered_map<std::string, double>{}, value));
}

void test_scene_expression_compiled_expression_can_be_rounded_by_callers()
{
    double value = 0.0;

    TEST_ASSERT_TRUE(evaluateExpression("speed / 2", std::unordered_map<std::string, double>{{"speed", 5.0}}, value));
    TEST_ASSERT_EQUAL_INT32(3, static_cast<int32_t>(std::lround(value)));
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_expression_parser_accepts_valid_expression);
    RUN_TEST(test_scene_expression_parser_rejects_invalid_expression);
    RUN_TEST(test_scene_expression_compiled_expression_honors_precedence);
    RUN_TEST(test_scene_expression_compiled_expression_honors_parentheses_and_unary_minus);
    RUN_TEST(test_scene_expression_compiled_expression_resolves_symbols_and_functions);
    RUN_TEST(test_scene_expression_compiled_expression_rejects_unknown_symbol_and_divide_by_zero);
    RUN_TEST(test_scene_expression_compiled_expression_can_be_rounded_by_callers);
    return UNITY_END();
}

int run_test_a5_scene_expression()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
