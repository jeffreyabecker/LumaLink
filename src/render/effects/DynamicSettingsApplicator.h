#pragma once

#include <functional>
#include <map>
#include <string_view>
#include <utility>

#include "render/EffectParameters.h"

namespace PicoLED::Render::EffectsHelper
{

template <typename TSettings> class DynamicSettingsApplicator
{
  private:
    std::map<std::string_view, std::function<void(const EffectParameterValue&, EffectRenderingContext&, TSettings&)>>
        applicators_;

  protected:
    explicit DynamicSettingsApplicator(
        std::map<std::string_view,
                 std::function<void(const EffectParameterValue&, EffectRenderingContext&, TSettings&)>>
            applicators)
        : applicators_(std::move(applicators))
    {
    }

  public:
    TSettings apply(const EffectParameterSet& parameters, EffectRenderingContext& context,
                    TSettings settings = {}) const
    {
        for (const auto& [parameterId, value] : parameters)
        {
            const auto applicatorIt = applicators_.find(parameterId);
            if (applicatorIt != applicators_.end())
            {
                applicatorIt->second(value, context, settings);
            }
        }

        return settings;
    }
};

} // namespace PicoLED::Render::EffectsHelper