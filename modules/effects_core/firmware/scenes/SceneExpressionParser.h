#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <string_view>

namespace lumalink
{

class SceneExpressionParser
{
  public:
    using SymbolResolver = std::function<bool(std::string_view identifier, double& value)>;
    using EvaluationResult = std::expected<double, std::string>;
    using CompiledExpression = std::function<EvaluationResult(SymbolResolver)>;

    static std::expected<CompiledExpression, std::string> parse(std::string_view expression);
};

} // namespace lumalink
