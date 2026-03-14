#pragma once

#include "module/EffectModule.h"

namespace PicoLED
{

class EffectsCoreModule : public EffectModule
{
  public:
    static constexpr std::string_view ModuleName = "effects.core";
    static constexpr std::string_view DefaultEffectId = "effects.core.default";
    static constexpr std::string_view DefaultEffectDisplayName = "Fill";
    static constexpr std::string_view DefaultEffectTags = "core,default,fallback,fill";
    static constexpr std::string_view BlinkEffectId = "effects.core.blink";
    static constexpr std::string_view BlinkEffectDisplayName = "Blink";
    static constexpr std::string_view BlinkEffectTags = "core,gate,blink";
    static constexpr std::string_view FadeEffectId = "effects.core.fade";
    static constexpr std::string_view FadeEffectDisplayName = "Fade";
    static constexpr std::string_view FadeEffectTags = "core,pulse,fade";
    static constexpr std::string_view WipeEffectId = "effects.core.wipe";
    static constexpr std::string_view WipeEffectDisplayName = "Wipe";
    static constexpr std::string_view WipeEffectTags = "core,motion,transition,wipe";
    static constexpr std::string_view SweepEffectId = "effects.core.sweep";
    static constexpr std::string_view SweepEffectDisplayName = "Sweep";
    static constexpr std::string_view SweepEffectTags = "core,motion,transition,sweep";
    static constexpr std::string_view ColorloopEffectId = "effects.core.colorloop";
    static constexpr std::string_view ColorloopEffectDisplayName = "Colorloop";
    static constexpr std::string_view ColorloopEffectTags = "core,color,cycle";
    static constexpr std::string_view IntensityOverlayEffectId = "effects.core.intensity-overlay";
    static constexpr std::string_view IntensityOverlayEffectDisplayName = "Intensity Overlay";
    static constexpr std::string_view IntensityOverlayEffectTags = "core,overlay,intensity,waveform";
    static constexpr std::string_view CatalogBoundary =
        "Baseline fallback plus all planned first-party 1D effects, organized in the UI by registration tags";

    EffectsCoreModule();

  protected:
    bool registerEffects(EffectRegistrar& registrar) override;
};

} // namespace PicoLED