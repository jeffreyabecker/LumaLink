#pragma once

#include <string>

#include "PicoLedConfig.h"

namespace PicoLED
{

struct DeviceConfig
{
    std::string name;
    std::string version;
};

inline const DeviceConfig StaticDeviceConfig{
    DeviceName,
    DeviceVersion,
};

} // namespace PicoLED