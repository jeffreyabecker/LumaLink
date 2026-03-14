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
    static constexpr std::string_view IntensityInTimeOverlayEffectId = "effects.core.intensity-in-time-overlay";
    static constexpr std::string_view IntensityInTimeOverlayEffectDisplayName = "Intensity In Time Overlay";
    static constexpr std::string_view IntensityInTimeOverlayEffectTags = "core,overlay,intensity,time,waveform";
    static constexpr std::string_view WipeEffectId = "effects.core.wipe";
    static constexpr std::string_view WipeEffectDisplayName = "Wipe";
    static constexpr std::string_view WipeEffectTags = "core,motion,transition,wipe";
    static constexpr std::string_view SweepEffectId = "effects.core.sweep";
    static constexpr std::string_view SweepEffectDisplayName = "Sweep";
    static constexpr std::string_view SweepEffectTags = "core,motion,transition,sweep";
    static constexpr std::string_view ColorloopEffectId = "effects.core.colorloop";
    static constexpr std::string_view ColorloopEffectDisplayName = "Colorloop";
    static constexpr std::string_view ColorloopEffectTags = "core,color,cycle";
    static constexpr std::string_view IntensityInSpaceOverlayEffectId = "effects.core.intensity-in-space-overlay";
    static constexpr std::string_view IntensityInSpaceOverlayEffectDisplayName = "Intensity In Space Overlay";
    static constexpr std::string_view IntensityInSpaceOverlayEffectTags = "core,overlay,intensity,space,waveform";
    static constexpr std::string_view CatalogBoundary =
        "Baseline fallback plus all planned first-party 1D effects, organized in the UI by registration tags";

    EffectsCoreModule();

  protected:
    bool registerEffects(EffectRegistrar& registrar) override;
};

} // namespace PicoLED