#pragma once

#include <concepts>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "render/BaseEffect.h"

namespace lumalink::render
{

template <typename T>
concept TypedEffectSettingsType = std::default_initializable<T> && std::copyable<T>;

template <TypedEffectSettingsType TEffectSettingsPublic, typename TEffectSettingsPublicSpec,
          TypedEffectSettingsType TEffectSettingsNormalized, typename TNormalizationSpec>
class TypedEffect : public BaseEffect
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
    using BaseEffect::setParameters;

        void setParameters(const std::vector<std::pair<std::string_view, EffectParameterValue>>& parameters,
                                             EffectRenderingContext& context)
        {
                auto mutableParameters = parameters;
                BaseEffect::setParameters(EffectParameterSet(mutableParameters.data(), mutableParameters.size()), context);
        }

    void setParameters(JsonObjectConst parameters, EffectRenderingContext& context) override
    {
        const auto publicSettings = lumalink::json::deserialize<TEffectSettingsPublic, TEffectSettingsPublicSpec>(parameters);
        if (!publicSettings.has_value())
        {
            setParameters(TEffectSettingsPublic{}, context);
            return;
        }

        setParameters(*publicSettings, context);
    }

    void setParameters(const TEffectSettingsPublic& newSettings, EffectRenderingContext& context)
    {
        const TEffectSettingsNormalized previousSettings = settings_;
        settingsPublic_ = newSettings;
        settings_ = lumalink::effect::normalization::normalize<TEffectSettingsNormalized, TNormalizationSpec>(
            settingsPublic_, context);
        onSettingsChanged(previousSettings, settings_);
    }

    const TEffectSettingsPublic& settings() const { return settingsPublic_; }
};

} // namespace lumalink::render