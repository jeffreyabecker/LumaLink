#pragma once

#include <span>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace lumalink
{
class IFindEffectRegistrations
{
  public:
    virtual ~IFindEffectRegistrations() = default;
    [[nodiscard]] virtual const render::EffectRegistration* find(std::string_view effectId) const = 0;
};

} // namespace lumalink