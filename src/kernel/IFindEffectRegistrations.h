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
class DefaultEffectRegistrationProvider : public IFindEffectRegistrations
{
    render::EffectRegistration defaultEffectRegistration_{
        .id = "default",
        .displayName = "Default Effect",
        .sourceModule = "Built-in",
        .description = "A fallback effect that produces no output.",
        .stageKind = render::EffectStageKind::Source,
        .parameters = {},
        .factory = []() -> render::BaseEffectPtr { return std::make_unique<render::NilEffect>(); },
    };

  public:
    DefaultEffectRegistrationProvider() = default;

    [[nodiscard]] const render::EffectRegistration* find(std::string_view effectId) const override
    {
        return &defaultEffectRegistration_;
    }
};

} // namespace lumalink