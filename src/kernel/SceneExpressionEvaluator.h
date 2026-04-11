#pragma once

#include <functional>
#include <string_view>
#include <unordered_map>

#include "kernel/SceneExpressionParser.h"

namespace lumalink
{

class SceneExpressionEvaluator
{
  public:
    using SymbolResolver = std::function<bool(std::string_view identifier, double& value)>;

    [[nodiscard]] bool evaluate(const SceneExpressionProgram& program, const SymbolResolver& resolver,
                                double& value) const;
    [[nodiscard]] bool evaluate(std::string_view expression, const SymbolResolver& resolver, double& value) const;
    [[nodiscard]] bool evaluateRounded(std::string_view expression, const SymbolResolver& resolver,
                                       double& value) const;
    [[nodiscard]] bool evaluate(std::string_view expression, const std::unordered_map<std::string, double>& symbols,
                                double& value) const;

  private:
    SceneExpressionParser parser_{};
};

} // namespace lumalink
