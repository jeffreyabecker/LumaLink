#pragma once

#include <span>
#include <vector>

#include "CatalogTypes.h"
#include "IFindEffectRegistrations.h"

namespace lumalink
{
class EffectManager : public IFindEffectRegistrations
{
  public:
    EffectManager() = default;

    bool registerEffect(effects::EffectRegistration registration);
    const effects::EffectRegistration* find(std::string_view effectId) const;
    std::span<const effects::EffectRegistration> registrations() const;

  private:
    std::vector<effects::EffectRegistration> registrations_{};
};

} // namespace lumalink