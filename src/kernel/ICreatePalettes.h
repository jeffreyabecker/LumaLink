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

} // namespace lumalink