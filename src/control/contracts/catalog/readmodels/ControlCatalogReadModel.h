#pragma once

#include <cstdint>
#include <vector>

#include "control/contracts/catalog/ControlContractDescriptor.h"

namespace PicoLED
{

struct ControlCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogGeneration = 0;
    std::vector<ControlContractDescriptor> contracts;
};

} // namespace PicoLED