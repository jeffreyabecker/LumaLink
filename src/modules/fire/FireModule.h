#pragma once

#include "module/Module.h"

namespace PicoLED::Fire
{

class FireModule : public PicoLED::Module
{
  public:
    static constexpr std::string_view ModuleName = "effects.fire";
    static constexpr std::string_view FireHeatFieldPaletteId = "effects.fire.chroma-palette";
    static constexpr std::string_view FireHeatFieldPaletteDisplayName = "Fire Heat Field Palette";
    static constexpr std::string_view FireBrightnessOverlayEffectId = "effects.fire.brightness-overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectDisplayName = "Fire Brightness Overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectTags = "fire,overlay,brightness,hotspot";

    FireModule();

    bool registerEffects(PicoLED::EffectManager& effectManager) override;
    bool registerPalettes(PicoLED::PaletteCatalogStore& paletteCatalogStore) override;
};

} // namespace PicoLED::Fire
