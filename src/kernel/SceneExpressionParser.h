#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lumalink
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

    [[nodiscard]] bool operator==(const SceneExpressionInstruction& other) const = default;
};

struct SceneExpressionProgram
{
    std::vector<SceneExpressionInstruction> instructions;

    [[nodiscard]] bool operator==(const SceneExpressionProgram& other) const = default;
};

class SceneExpressionParser
{
  public:
    [[nodiscard]] bool parse(std::string_view expression, SceneExpressionProgram& program) const;
};

} // namespace lumalink
