#include "modules/effects_core/firmware/scenes/SceneExpressionParser.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <vector>

namespace lumalink
{

namespace
{

enum class SceneExpressionOpcode : uint8_t
{
    PushLiteral,
    PushIdentifier,
    Add,
    Subtract,
    Multiply,
    Divide,
    Negate,
    CallMin,
    CallMax,
    CallClamp,
    CallAbs,
};

struct SceneExpressionInstruction
{
    SceneExpressionOpcode opcode = SceneExpressionOpcode::PushLiteral;
    double literalValue = 0.0;
    std::string identifier;
};

using SceneExpressionProgram = std::vector<SceneExpressionInstruction>;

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

SceneExpressionParser::EvaluationResult evaluateProgram(const SceneExpressionProgram& program,
                                                        const SceneExpressionParser::SymbolResolver& resolver)
{
    std::vector<double> stack;
    stack.reserve(program.size());

    for (const SceneExpressionInstruction& instruction : program)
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
                    return std::unexpected("Unknown symbol: " + instruction.identifier);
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
                    return std::unexpected("Invalid addition operands");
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
                    return std::unexpected("Invalid subtraction operands");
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
                    return std::unexpected("Invalid multiplication operands");
                }

                stack.push_back(lhs * rhs);
                break;
            }

            case SceneExpressionOpcode::Divide:
            {
                double lhs = 0.0;
                double rhs = 0.0;
                if (!popBinary(stack, lhs, rhs))
                {
                    return std::unexpected("Invalid division operands");
                }

                if (rhs == 0.0)
                {
                    return std::unexpected("Division by zero");
                }

                stack.push_back(lhs / rhs);
                break;
            }

            case SceneExpressionOpcode::Negate:
            {
                double unaryValue = 0.0;
                if (!popUnary(stack, unaryValue))
                {
                    return std::unexpected("Invalid negation operand");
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
                    return std::unexpected("Invalid min operands");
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
                    return std::unexpected("Invalid max operands");
                }

                stack.push_back(std::max(lhs, rhs));
                break;
            }

            case SceneExpressionOpcode::CallClamp:
            {
                if (stack.size() < 3U)
                {
                    return std::unexpected("Invalid clamp operands");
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
                    return std::unexpected("Invalid abs operand");
                }

                stack.push_back(std::abs(unaryValue));
                break;
            }
        }

        if (stack.empty() || !std::isfinite(stack.back()))
        {
            return std::unexpected("Expression produced a non-finite result");
        }
    }

    if (stack.size() != 1U || !std::isfinite(stack.back()))
    {
        return std::unexpected("Expression evaluation ended in an invalid state");
    }

    return stack.back();
}

class ParseState
{
  public:
    explicit ParseState(const std::string_view expression) : expression_(expression)
    {
    }

    std::expected<SceneExpressionProgram, std::string> parse()
    {
        position_ = 0;
        program_.clear();

        if (!parseExpression())
        {
            if (error_.empty())
            {
                error_ = "Invalid expression";
            }

            return std::unexpected(error_);
        }

        skipWhitespace();
        if (position_ != expression_.size())
        {
            return std::unexpected("Unexpected trailing input at position " + std::to_string(position_));
        }

        return program_;
    }

  private:
    bool parseExpression()
    {
        if (!parseTerm())
        {
            return false;
        }

        while (true)
        {
            skipWhitespace();
            if (match('+'))
            {
                if (!parseTerm())
                {
                    setError("Expected term after '+'");
                    return false;
                }

                emit(SceneExpressionOpcode::Add);
                continue;
            }

            if (match('-'))
            {
                if (!parseTerm())
                {
                    setError("Expected term after '-'");
                    return false;
                }

                emit(SceneExpressionOpcode::Subtract);
                continue;
            }

            return true;
        }
    }

    bool parseTerm()
    {
        if (!parseFactor())
        {
            return false;
        }

        while (true)
        {
            skipWhitespace();
            if (match('*'))
            {
                if (!parseFactor())
                {
                    setError("Expected factor after '*'");
                    return false;
                }

                emit(SceneExpressionOpcode::Multiply);
                continue;
            }

            if (match('/'))
            {
                if (!parseFactor())
                {
                    setError("Expected factor after '/'");
                    return false;
                }

                emit(SceneExpressionOpcode::Divide);
                continue;
            }

            return true;
        }
    }

    bool parseFactor()
    {
        skipWhitespace();
        if (match('-'))
        {
            if (!parseFactor())
            {
                setError("Expected factor after unary '-'");
                return false;
            }

            emit(SceneExpressionOpcode::Negate);
            return true;
        }

        return parsePrimary();
    }

    bool parsePrimary()
    {
        skipWhitespace();
        if (match('('))
        {
            if (!parseExpression())
            {
                return false;
            }

            skipWhitespace();
            if (!match(')'))
            {
                setError("Expected closing ')' ");
                return false;
            }

            return true;
        }

        if (position_ >= expression_.size())
        {
            setError("Unexpected end of expression");
            return false;
        }

        const char current = expression_[position_];
        if (std::isalpha(static_cast<unsigned char>(current)) != 0 || current == '_')
        {
            std::string identifier;
            if (!parseIdentifier(identifier))
            {
                setError("Expected identifier");
                return false;
            }

            skipWhitespace();
            if (match('('))
            {
                return parseFunctionCall(identifier);
            }

            emitIdentifier(std::move(identifier));
            return true;
        }

        setError("Expected number, identifier, or parenthesized expression");
        return parseNumber();
    }

    bool parseFunctionCall(const std::string& name)
    {
        std::size_t argumentCount = 0;
        skipWhitespace();
        if (!match(')'))
        {
            while (true)
            {
                if (!parseExpression())
                {
                    setError("Expected function argument");
                    return false;
                }

                ++argumentCount;
                skipWhitespace();
                if (match(')'))
                {
                    break;
                }

                if (!match(','))
                {
                    setError("Expected ',' between function arguments");
                    return false;
                }
            }
        }

        if (name == "min" && argumentCount == 2U)
        {
            emit(SceneExpressionOpcode::CallMin);
            return true;
        }

        if (name == "max" && argumentCount == 2U)
        {
            emit(SceneExpressionOpcode::CallMax);
            return true;
        }

        if (name == "clamp" && argumentCount == 3U)
        {
            emit(SceneExpressionOpcode::CallClamp);
            return true;
        }

        if (name == "abs" && argumentCount == 1U)
        {
            emit(SceneExpressionOpcode::CallAbs);
            return true;
        }

        setError("Unsupported function or argument count for '" + name + "'");
        return false;
    }

    bool parseIdentifier(std::string& identifier)
    {
        const std::size_t start = position_;
        while (position_ < expression_.size())
        {
            const char current = expression_[position_];
            if (std::isalnum(static_cast<unsigned char>(current)) == 0 && current != '_')
            {
                break;
            }

            ++position_;
        }

        if (position_ == start)
        {
            setError("Expected identifier");
            return false;
        }

        identifier.assign(expression_.substr(start, position_ - start));
        return true;
    }

    bool parseNumber()
    {
        const std::size_t start = position_;
        bool sawDigit = false;
        bool sawDot = false;
        while (position_ < expression_.size())
        {
            const char current = expression_[position_];
            if (std::isdigit(static_cast<unsigned char>(current)) != 0)
            {
                sawDigit = true;
                ++position_;
                continue;
            }

            if (current == '.' && !sawDot)
            {
                sawDot = true;
                ++position_;
                continue;
            }

            break;
        }

        if (!sawDigit)
        {
            setError("Expected number literal");
            return false;
        }

        const std::string number(expression_.substr(start, position_ - start));
        char* endPointer = nullptr;
        const double value = std::strtod(number.c_str(), &endPointer);
        if (endPointer == nullptr || *endPointer != '\0')
        {
            setError("Invalid number literal: " + number);
            return false;
        }

        emitLiteral(value);
        return true;
    }

    void skipWhitespace()
    {
        while (position_ < expression_.size() && std::isspace(static_cast<unsigned char>(expression_[position_])) != 0)
        {
            ++position_;
        }
    }

    bool match(const char token)
    {
        if (position_ < expression_.size() && expression_[position_] == token)
        {
            ++position_;
            return true;
        }

        return false;
    }

    void emit(const SceneExpressionOpcode opcode)
    {
        SceneExpressionInstruction instruction;
        instruction.opcode = opcode;
        program_.push_back(std::move(instruction));
    }

    void emitLiteral(const double value)
    {
        SceneExpressionInstruction instruction;
        instruction.opcode = SceneExpressionOpcode::PushLiteral;
        instruction.literalValue = value;
        program_.push_back(std::move(instruction));
    }

    void emitIdentifier(std::string&& identifier)
    {
        SceneExpressionInstruction instruction;
        instruction.opcode = SceneExpressionOpcode::PushIdentifier;
        instruction.identifier = std::move(identifier);
        program_.push_back(std::move(instruction));
    }

    void setError(std::string error)
    {
        if (error_.empty())
        {
            error_ = std::move(error);
        }
    }

    std::string_view expression_;
    SceneExpressionProgram program_{};
    std::string error_{};
    std::size_t position_ = 0;
};

} // namespace

std::expected<SceneExpressionParser::CompiledExpression, std::string> SceneExpressionParser::parse(
    const std::string_view expression)
{
    auto program = ParseState(expression).parse();
    if (!program.has_value())
    {
        return std::unexpected(program.error());
    }

    return [instructions = std::move(*program)](SymbolResolver resolver) -> EvaluationResult
    {
        return evaluateProgram(instructions, resolver);
    };
}

} // namespace lumalink
