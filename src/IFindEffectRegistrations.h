#pragma once

#include <span>
#include <vector>

#include "EffectRegistration.h"

namespace lumalink
{
class IFindEffectRegistrations
{
  public:
    virtual ~IFindEffectRegistrations() = default;
     virtual const render::EffectRegistration* find(std::string_view effectId) const = 0;
};
class DefaultEffectRegistrationProvider : public IFindEffectRegistrations
{
    render::EffectRegistration defaultEffectRegistration_{
        .id = "default",
        .displayName = "Default Effect",
        .sourceModule = "Built-in",
        .description = "A fallback effect that produces no output.",
        .stageKind = render::EffectStageKind::Source,
        .getJsonSchema = []() -> JsonDocument { return render::makeEmptyEffectParameterSchema(); },
        .validateParameters = render::makeObjectParameterValidator(),
        .factory = []() -> render::BaseEffectPtr { return std::make_unique<render::NilEffect>(); },
    };

  public:
    DefaultEffectRegistrationProvider() = default;

     const render::EffectRegistration* find(std::string_view effectId) const override
    {
        return &defaultEffectRegistration_;
    }
};

} // namespace lumalink