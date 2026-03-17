#pragma once

#include "module/Module.h"

namespace PicoLED::Fire
{

class FireModule : public PicoLED::Module
{
  public:
    static constexpr std::string_view ModuleName = "effects.fire";
    static constexpr std::string_view FireChromaPaletteId = "effects.fire.chroma-palette";
    static constexpr std::string_view FireChromaPaletteDisplayName = "Fire Chroma Palette";
    static constexpr std::string_view FireBrightnessOverlayEffectId = "effects.fire.brightness-overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectDisplayName = "Fire Brightness Overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectTags = "fire,overlay,brightness,hotspot";

    FireModule();

    bool configure(PicoLED::Kernel& kernel) override;

  private:
    bool registered_ = false;
};

} // namespace PicoLED::Fire
