#pragma once

#include <string>

#include "LumaLinkConfig.h"

namespace LumaLink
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

} // namespace LumaLink