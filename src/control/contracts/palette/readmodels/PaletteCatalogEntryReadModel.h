#pragma once

#include <string>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace PicoLED
{

namespace PaletteControl
{

struct PaletteCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

} // namespace PaletteControl

} // namespace PicoLED