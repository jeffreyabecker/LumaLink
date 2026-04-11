#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <unordered_map>

#include "modules/effects_core/firmware/scenes/SceneExpressionEvaluator.h"
#include "modules/effects_core/firmware/scenes/SceneExpressionParser.h"

namespace
{

using lumalink::SceneExpressionEvaluator;
using lumalink::SceneExpressionParser;
using lumalink::SceneExpressionProgram;

void test_scene_expression_parser_accepts_valid_expression()
{
    SceneExpressionParser parser;
    SceneExpressionProgram program;

    TEST_ASSERT_TRUE(parser.parse("1 + 2 * 3", program));
    TEST_ASSERT_GREATER_THAN_UINT32(0U, static_cast<uint32_t>(program.instructions.size()));
}

void test_scene_expression_parser_rejects_invalid_expression()
{
    SceneExpressionParser parser;
    SceneExpressionProgram program;

    TEST_ASSERT_FALSE(parser.parse("1 +", program));
    TEST_ASSERT_FALSE(parser.parse("clamp(1,2)", program));
    TEST_ASSERT_FALSE(parser.parse("(1 + 2", program));
}

void test_scene_expression_evaluator_honors_precedence()
{
    SceneExpressionEvaluator evaluator;
    double value = 0.0;

    TEST_ASSERT_TRUE(evaluator.evaluate("1 + 2 * 3", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 7.0f, static_cast<float>(value));
}

void test_scene_expression_evaluator_honors_parentheses_and_unary_minus()
{
    SceneExpressionEvaluator evaluator;
    double value = 0.0;

    TEST_ASSERT_TRUE(evaluator.evaluate("-(2 + 3) * 4", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, -20.0f, static_cast<float>(value));
}

void test_scene_expression_evaluator_resolves_symbols_and_functions()
{
    SceneExpressionEvaluator evaluator;

    std::unordered_map<std::string, double> symbols = {{"speed", 3.0}, {"ms_per_tick", 25.0}};

    double phaseRate = 0.0;
    TEST_ASSERT_TRUE(evaluator.evaluate("clamp(speed * -3800 + 42000, 0, 50000)", symbols, phaseRate));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 30600.0f, static_cast<float>(phaseRate));

    double cycleRate = 0.0;
    TEST_ASSERT_TRUE(evaluator.evaluate("6000 / ms_per_tick", symbols, cycleRate));
    TEST_ASSERT_FLOAT_WITHIN(0.000001f, 240.0f, static_cast<float>(cycleRate));
}

void test_scene_expression_evaluator_rejects_unknown_symbol_and_divide_by_zero()
{
    SceneExpressionEvaluator evaluator;
    double value = 0.0;

    TEST_ASSERT_FALSE(evaluator.evaluate("missing + 1", std::unordered_map<std::string, double>{}, value));
    TEST_ASSERT_FALSE(evaluator.evaluate("10 / 0", std::unordered_map<std::string, double>{}, value));
}

} // namespace

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_scene_expression_parser_accepts_valid_expression);
    RUN_TEST(test_scene_expression_parser_rejects_invalid_expression);
    RUN_TEST(test_scene_expression_evaluator_honors_precedence);
    RUN_TEST(test_scene_expression_evaluator_honors_parentheses_and_unary_minus);
    RUN_TEST(test_scene_expression_evaluator_resolves_symbols_and_functions);
    RUN_TEST(test_scene_expression_evaluator_rejects_unknown_symbol_and_divide_by_zero);
    return UNITY_END();
}

int run_test_a5_scene_expression()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
