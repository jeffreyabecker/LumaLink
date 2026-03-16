#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/effects/readmodels/EffectCatalogEntryReadModel.h"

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
    std::vector<Render::EffectParameterDescriptor> parameters;
};
struct EffectCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntryReadModel> effects;
};

} // namespace EffectControl

} // namespace PicoLED