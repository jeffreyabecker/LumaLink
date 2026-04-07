#include "kernel/SceneExpressionParser.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace LumaLink
{

namespace
{

class ParseState
{
  public:
    ParseState(const std::string_view expression, SceneExpressionProgram& program)
        : expression_(expression), program_(program)
    {
    }

    [[nodiscard]] bool parse()
    {
        position_ = 0;
        program_.instructions.clear();

        if (!parseExpression())
        {
            return false;
        }

        skipWhitespace();
        return position_ == expression_.size();
    }

  private:
    [[nodiscard]] bool parseExpression()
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
                    return false;
                }

                emit(SceneExpressionOpcode::Add);
                continue;
            }

            if (match('-'))
            {
                if (!parseTerm())
                {
                    return false;
                }

                emit(SceneExpressionOpcode::Subtract);
                continue;
            }

            return true;
        }
    }

    [[nodiscard]] bool parseTerm()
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
                    return false;
                }

                emit(SceneExpressionOpcode::Multiply);
                continue;
            }

            if (match('/'))
            {
                if (!parseFactor())
                {
                    return false;
                }

                emit(SceneExpressionOpcode::Divide);
                continue;
            }

            return true;
        }
    }

    [[nodiscard]] bool parseFactor()
    {
        skipWhitespace();
        if (match('-'))
        {
            if (!parseFactor())
            {
                return false;
            }

            emit(SceneExpressionOpcode::Negate);
            return true;
        }

        return parsePrimary();
    }

    [[nodiscard]] bool parsePrimary()
    {
        skipWhitespace();
        if (match('('))
        {
            if (!parseExpression())
            {
                return false;
            }

            skipWhitespace();
            return match(')');
        }

        if (position_ >= expression_.size())
        {
            return false;
        }

        const char current = expression_[position_];
        if (std::isalpha(static_cast<unsigned char>(current)) != 0 || current == '_')
        {
            std::string identifier;
            if (!parseIdentifier(identifier))
            {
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

        return parseNumber();
    }

    [[nodiscard]] bool parseFunctionCall(const std::string& name)
    {
        std::size_t argumentCount = 0;
        skipWhitespace();
        if (!match(')'))
        {
            while (true)
            {
                if (!parseExpression())
                {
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

        return false;
    }

    [[nodiscard]] bool parseIdentifier(std::string& identifier)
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
            return false;
        }

        identifier.assign(expression_.substr(start, position_ - start));
        return true;
    }

    [[nodiscard]] bool parseNumber()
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
            return false;
        }

        const std::string number(expression_.substr(start, position_ - start));
        char* endPointer = nullptr;
        const double value = std::strtod(number.c_str(), &endPointer);
        if (endPointer == nullptr || *endPointer != '\0')
        {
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

    [[nodiscard]] bool match(const char token)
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
        program_.instructions.push_back(std::move(instruction));
    }

    void emitLiteral(const double value)
    {
        SceneExpressionInstruction instruction;
        instruction.opcode = SceneExpressionOpcode::PushLiteral;
        instruction.literalValue = value;
        program_.instructions.push_back(std::move(instruction));
    }

    void emitIdentifier(std::string&& identifier)
    {
        SceneExpressionInstruction instruction;
        instruction.opcode = SceneExpressionOpcode::PushIdentifier;
        instruction.identifier = std::move(identifier);
        program_.instructions.push_back(std::move(instruction));
    }

    std::string_view expression_;
    SceneExpressionProgram& program_;
    std::size_t position_ = 0;
};

} // namespace

bool SceneExpressionParser::parse(const std::string_view expression, SceneExpressionProgram& program) const
{
    ParseState parser(expression, program);
    return parser.parse();
}

} // namespace LumaLink
