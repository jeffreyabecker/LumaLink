#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/PaletteDomainCompat.h"
#include "colors/palette/Palette.h"
#include "colors/palette/Sampling.h"
#include "colors/palette/Generators.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink::test
{

inline RuntimePaletteHandle makeStopPalette(std::string_view stops)
{
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(std::string(stops).c_str());
}

inline RuntimePalette makeSolidPalette(const lw::Color& color)
{
    return RuntimePalette({
        {0U, color},
        {lumalink::PaletteDomainMaxIndex, color},
    });
}

inline std::string makeFullRangeStopPaletteSource(std::string_view startColorHex, std::string_view endColorHex)
{
    return lumalink::effects::makeFullRangeStopPaletteSource(startColorHex, endColorHex);
}

inline RuntimePaletteFactory makeStopPaletteFactory(std::string_view stops)
{
    const std::string stopsCopy(stops);
    return [stopsCopy]() -> RuntimePaletteHandle { return makeStopPalette(stopsCopy); };
}

inline RuntimePaletteFactory makeRainbowPaletteFactory(uint32_t stopCount = 16, uint32_t saturation = 255,
                                                       uint32_t brightness = 255, uint32_t hueOffset = 0)
{
    return [stopCountText = std::to_string(stopCount), saturationText = std::to_string(saturation),
            brightnessText = std::to_string(brightness),
            hueOffsetText = std::to_string(hueOffset)]() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<lw::Color>>();
        std::array<RuntimePaletteInterface::SettingsEntry, 4> settings{{
            {"stop_count", stopCountText.c_str()},
            {"saturation", saturationText.c_str()},
            {"brightness", brightnessText.c_str()},
            {"hue_offset", hueOffsetText.c_str()},
        }};
        palette->updateSettings(settings);
        return palette;
    };
}

inline RuntimePaletteFactory makeTemporalRainbowPaletteFactory(uint32_t stopCount = 16, uint32_t saturation = 255,
                                                               uint32_t brightness = 255, uint32_t hueOffset = 0,
                                                               uint32_t stepIndex = 0)
{
    return [stopCountText = std::to_string(stopCount), saturationText = std::to_string(saturation),
            brightnessText = std::to_string(brightness), hueOffsetText = std::to_string(hueOffset),
            stepIndexText = std::to_string(stepIndex)]() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<lw::Color>>();
        std::array<RuntimePaletteInterface::SettingsEntry, 5> settings{{
            {"stop_count", stopCountText.c_str()},
            {"saturation", saturationText.c_str()},
            {"brightness", brightnessText.c_str()},
            {"hue_offset", hueOffsetText.c_str()},
            {"step_index", stepIndexText.c_str()},
        }};
        palette->updateSettings(settings);
        return palette;
    };
}

inline RuntimePaletteFactory makeRandomSmoothPaletteFactory(uint32_t stopCount = 8, uint32_t seed = 3237998097U,
                                                            uint32_t progressStep = 12)
{
    return [stopCountText = std::to_string(stopCount), seedText = std::to_string(seed),
            progressStepText = std::to_string(progressStep)]() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<lw::Color>>();
        std::array<RuntimePaletteInterface::SettingsEntry, 3> settings{{
            {"stop_count", stopCountText.c_str()},
            {"seed", seedText.c_str()},
            {"progress_step", progressStepText.c_str()},
        }};
        palette->updateSettings(settings);
        return palette;
    };
}

inline RuntimePaletteFactory makeRandomCyclePaletteFactory(uint32_t stopCount = 8, uint32_t seed = 324508639U,
                                                           uint32_t cycleStep = 8)
{
    return [stopCountText = std::to_string(stopCount), seedText = std::to_string(seed),
            cycleStepText = std::to_string(cycleStep)]() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<lw::Color>>();
        std::array<RuntimePaletteInterface::SettingsEntry, 3> settings{{
            {"stop_count", stopCountText.c_str()},
            {"seed", seedText.c_str()},
            {"cycle_step", cycleStepText.c_str()},
        }};
        palette->updateSettings(settings);
        return palette;
    };
}

} // namespace lumalink::test
