#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "render/RenderTiming.h"

namespace lumalink
{

struct RuntimeControlSnapshot
{
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};
};

class IRuntimeControlSurface
{
  public:
    virtual ~IRuntimeControlSurface() = default;

     virtual RuntimeControlSnapshot getRuntimeControlSnapshot() const = 0;
    virtual bool requestOrderlyShutdown() = 0;
    virtual bool requestReboot() = 0;
};

} // namespace lumalink
