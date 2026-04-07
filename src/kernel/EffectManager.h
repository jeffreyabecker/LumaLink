#pragma once

#include <span>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace lumalink
{

class EffectManager
{
  public:
    EffectManager() = default;

    [[nodiscard]] bool registerEffect(render::EffectRegistration registration);
    [[nodiscard]] const render::EffectRegistration* find(std::string_view effectId) const;
    [[nodiscard]] std::span<const render::EffectRegistration> registrations() const;

  private:
    std::vector<render::EffectRegistration> registrations_{};
};

} // namespace lumalink