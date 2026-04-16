#pragma once

#include <concepts>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"

namespace lumalink::effects
{

template <typename T>
concept TypedEffectSettingsType = std::default_initializable<T> && std::copyable<T>;

template <TypedEffectSettingsType TEffectSettingsPublic, typename TEffectSettingsPublicSpec,
          TypedEffectSettingsType TEffectSettingsNormalized, typename TNormalizationSpec,
          typename TEffectSettingsPublicBinding = void>
class TypedEffect : public render::BaseEffect
{
  protected:
    TEffectSettingsNormalized settings_{};
    TEffectSettingsPublic settingsPublic_{};

    virtual void onSettingsChanged(const TEffectSettingsNormalized& previousSettings,
                                   const TEffectSettingsNormalized& currentSettings)
    {
        (void)previousSettings;
        (void)currentSettings;
    }

  public:
    using render::BaseEffect::setParameters;

        void setParameters(const std::vector<std::pair<std::string_view, render::EffectParameterValue>>& parameters,
                                             render::EffectRenderingContext& context)
        {
                auto mutableParameters = parameters;
                render::BaseEffect::setParameters(
                    render::EffectParameterSet(mutableParameters.data(), mutableParameters.size()), context);
        }

    void setParameters(JsonVariantConst parameters, render::EffectRenderingContext& context) override
    {
        if (!parameters.is<JsonObjectConst>())
        {
            setParameters(TEffectSettingsPublic{}, context);
            return;
        }

        const auto publicSettings = lumalink::json::deserialize<TEffectSettingsPublic,
                                                                TEffectSettingsPublicSpec,
                                                                TEffectSettingsPublicBinding>(parameters);
        if (!publicSettings.has_value())
        {
            setParameters(TEffectSettingsPublic{}, context);
            return;
        }

        setParameters(*publicSettings, context);
    }

    void setParameters(const TEffectSettingsPublic& newSettings, render::EffectRenderingContext& context)
    {
        const TEffectSettingsNormalized previousSettings = settings_;
        settingsPublic_ = newSettings;
        settings_ = lumalink::effects::normalization::normalize<TEffectSettingsNormalized, TNormalizationSpec>(
            settingsPublic_, context);
        onSettingsChanged(previousSettings, settings_);
    }

    const TEffectSettingsPublic& settings() const { return settingsPublic_; }
};

} // namespace lumalink::effects