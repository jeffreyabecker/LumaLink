#pragma once

#include <functional>
#include <string_view>
#include <unordered_map>

#include "modules/effects_core/firmware/scenes/SceneExpressionParser.h"

namespace lumalink
{

class SceneExpressionEvaluator
{
  public:
    using SymbolResolver = std::function<bool(std::string_view identifier, double& value)>;

     bool evaluate(const SceneExpressionProgram& program, const SymbolResolver& resolver,
                                double& value) const;
     bool evaluate(std::string_view expression, const SymbolResolver& resolver, double& value) const;
     bool evaluateRounded(std::string_view expression, const SymbolResolver& resolver,
                                       double& value) const;
     bool evaluate(std::string_view expression, const std::unordered_map<std::string, double>& symbols,
                                double& value) const;

  private:
    SceneExpressionParser parser_{};
};

} // namespace lumalink
