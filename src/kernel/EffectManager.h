#pragma once

#include <span>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace LumaLink
{

class EffectManager
{
  public:
    EffectManager() = default;

    [[nodiscard]] bool registerEffect(Render::EffectRegistration registration);
    [[nodiscard]] const Render::EffectRegistration* find(std::string_view effectId) const;
    [[nodiscard]] std::span<const Render::EffectRegistration> registrations() const;

  private:
    std::vector<Render::EffectRegistration> registrations_{};
};

} // namespace LumaLink