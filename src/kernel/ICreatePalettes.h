#pragma once

#include <string_view>

#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

class ICreatePalettes
{
  public:
    virtual ~ICreatePalettes() = default;
    [[nodiscard]] virtual RuntimePaletteHandle createPalette(std::string_view source) const = 0;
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

    [[nodiscard]] RuntimePaletteHandle createPalette(std::string_view source) const override
    {
        return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(source.data());
    }
};

} // namespace lumalink