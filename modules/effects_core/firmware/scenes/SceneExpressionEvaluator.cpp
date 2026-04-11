#include "modules/effects_core/firmware/scenes/SceneExpressionEvaluator.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumalink
{

namespace
{

 bool popUnary(std::vector<double>& stack, double& value)
{
    if (stack.empty())
    {
        return false;
    }

    value = stack.back();
    stack.pop_back();
    return true;
}

 bool popBinary(std::vector<double>& stack, double& lhs, double& rhs)
{
    if (stack.size() < 2U)
    {
        return false;
    }

    rhs = stack.back();
    stack.pop_back();
    lhs = stack.back();
    stack.pop_back();
    return true;
}

} // namespace

bool SceneExpressionEvaluator::evaluate(const SceneExpressionProgram& program, const SymbolResolver& resolver,
                                        double& value) const
{
    std::vector<double> stack;
    stack.reserve(program.instructions.size());

    for (const SceneExpressionInstruction& instruction : program.instructions)
    {
        switch (instruction.opcode)
        {
            case SceneExpressionOpcode::PushLiteral:
                stack.push_back(instruction.literalValue);
                break;

            case SceneExpressionOpcode::PushIdentifier:
            {
                double resolvedValue = 0.0;
                if (!resolver(instruction.identifier, resolvedValue))
                {
                    return false;
                }

                stack.push_back(resolvedValue);
                break;
            }

            case SceneExpressionOpcode::Add:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return false;
                }

                stack.push_back(lhs + rhs);
                break;
            }

            case SceneExpressionOpcode::Subtract:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return false;
                }

                stack.push_back(lhs - rhs);
                break;
            }

            case SceneExpressionOpcode::Multiply:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return false;
                }

                stack.push_back(lhs * rhs);
                break;
            }

            case SceneExpressionOpcode::Divide:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs) || rhs == 0.0)
                {
                    return false;
                }

                stack.push_back(lhs / rhs);
                break;
            }

            case SceneExpressionOpcode::Negate:
            {
                double unaryValue = 0.0;
                if (!popUnary(stack, unaryValue))
                {
                    return false;
                }

                stack.push_back(-unaryValue);
                break;
            }

            case SceneExpressionOpcode::CallMin:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return false;
                }

                stack.push_back(std::min(lhs, rhs));
                break;
            }

            case SceneExpressionOpcode::CallMax:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return false;
                }

                stack.push_back(std::max(lhs, rhs));
                break;
            }

            case SceneExpressionOpcode::CallClamp:
            {
                if (stack.size() < 3U)
                {
                    return false;
                }

                const double maximum = stack.back();
                stack.pop_back();
                const double minimum = stack.back();
                stack.pop_back();
                const double source = stack.back();
                stack.pop_back();

                stack.push_back(std::clamp(source, minimum, maximum));
                break;
            }

            case SceneExpressionOpcode::CallAbs:
            {
                double unaryValue = 0.0;
                if (!popUnary(stack, unaryValue))
                {
                    return false;
                }

                stack.push_back(std::abs(unaryValue));
                break;
            }
        }

        if (stack.empty() || !std::isfinite(stack.back()))
        {
            return false;
        }
    }

    if (stack.size() != 1U || !std::isfinite(stack.back()))
    {
        return false;
    }

    value = stack.back();
    return true;
}

bool SceneExpressionEvaluator::evaluate(const std::string_view expression, const SymbolResolver& resolver,
                                        double& value) const
{
    SceneExpressionProgram program;
    if (!parser_.parse(expression, program))
    {
        return false;
    }

    return evaluate(program, resolver, value);
}

bool SceneExpressionEvaluator::evaluateRounded(const std::string_view expression, const SymbolResolver& resolver,
                                               double& value) const
{
    double evaluatedValue = 0.0;
    if (!evaluate(expression, resolver, evaluatedValue))
    {
        return false;
    }

    value = std::round(evaluatedValue);
    return std::isfinite(value);
}

bool SceneExpressionEvaluator::evaluate(const std::string_view expression,
                                        const std::unordered_map<std::string, double>& symbols, double& value) const
{
    const SymbolResolver resolver = [&symbols](const std::string_view identifier, double& resolvedValue)
    {
        const auto iterator = symbols.find(std::string(identifier));
        if (iterator == symbols.end())
        {
            return false;
        }

        resolvedValue = iterator->second;
        return true;
    };

    return evaluate(expression, resolver, value);
}

} // namespace lumalink
