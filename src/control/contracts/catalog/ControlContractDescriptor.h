#pragma once

#include <string>

#include "control/contracts/catalog/ControlContractKind.h"

namespace PicoLED
{

struct ControlContractDescriptor
{
    std::string id;
    ControlContractKind kind = ControlContractKind::Command;
    std::string provider;
    std::string requestSchema;
    std::string responseSchema;
    bool enabled = true;
    bool stateMutating = false;
};

} // namespace PicoLED