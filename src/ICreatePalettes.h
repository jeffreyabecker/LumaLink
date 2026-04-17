#pragma once

#include <string>
#include <string_view>

#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

class ICreatePalettes
{
  public:
    virtual ~ICreatePalettes() = default;
    virtual RuntimePaletteHandle createPalette(std::string_view source) const = 0;
};
class DefaultPaletteCreator : public ICreatePalettes
{
  private:
    lw::colors::palettes::Palette<lw::Color> defaultPalette_
    {
        {0, lw::Color{0, 0, 0}},
        {
            PaletteDomainMaxIndex, lw::Color{255, 255, 255}
        }
    };

  public:
    DefaultPaletteCreator() = default;

    RuntimePaletteHandle createPalette(std::string_view source) const override
    {
        const std::string sourceText(source);
        auto result = ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(sourceText.c_str());
        if(!result)
        {
            result = std::make_unique<lw::colors::palettes::Palette<lw::Color>>(defaultPalette_);
        }

        return result;
    }
};

} // namespace lumalink