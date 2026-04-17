#pragma once

#include "module/Module.h"

namespace lumalink
{

class EffectManager;
class Logger;
class PaletteCatalogStore;
} // namespace lumalink

namespace lumalink::fire
{

class FireModule : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "effects.fire";
    static constexpr std::string_view FireHeatFieldPaletteId = "effects.fire.chroma-palette";
    static constexpr std::string_view FireHeatFieldPaletteDisplayName = "Fire Heat Field Palette";
    static constexpr std::string_view FireBrightnessOverlayEffectId = "effects.fire.brightness-overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectDisplayName = "Fire Brightness Overlay";
    static constexpr std::string_view FireBrightnessOverlayEffectTags = "fire,overlay,brightness,hotspot";

    explicit FireModule(lumalink::Logger& logger);

    bool configure(ServiceRegistry& services);

  private:
    lumalink::Logger& logger_;
};

} // namespace lumalink::fire
