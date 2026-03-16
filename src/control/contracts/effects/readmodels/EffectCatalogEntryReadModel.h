#pragma once

#include <string>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace PicoLED
{

namespace EffectControl
{

struct EffectCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    Render::EffectPaletteDescriptor palette;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

} // namespace EffectControl

} // namespace PicoLED