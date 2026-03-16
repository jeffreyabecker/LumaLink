#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/effects/readmodels/EffectCatalogEntryReadModel.h"

namespace PicoLED
{

namespace EffectControl
{

struct EffectCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntryReadModel> effects;
};

} // namespace EffectControl

} // namespace PicoLED