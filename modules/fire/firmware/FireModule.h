#pragma once

#include "module/Module.h"

namespace LumaLink
{

class EffectManager;
class PaletteCatalogStore;
} // namespace LumaLink

namespace LumaLink::Fire
{

class FireModule : public LumaLink::Module
{
  public:
    static constexpr std::string_view ModuleName = "effects.fire";
    static constexpr std::string_view FireHeatFieldPaletteId = "effects.fire.chroma-palette";
    static constexpr std::string_view FireHeatFieldPaletteDisplayName = "Fire Heat Field Palette";
    static constexpr std::string_view FireBrightnessOverlayEffectId = "effects.fire.brightness-overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectDisplayName = "Fire Brightness Overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectTags = "fire,overlay,brightness,hotspot";

    FireModule();

    bool configure(ServiceRegistry& services);
};

} // namespace LumaLink::Fire
