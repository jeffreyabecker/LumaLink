#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "render/RenderTiming.h"

namespace LumaLink
{

struct RuntimeControlSnapshot
{
    uint32_t schemaVersion = 2;
    uint32_t stateVersion = 0;
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    uint32_t millisecondsPerTick = Render::RenderTickPeriodMs;
    std::vector<std::string> degradedReasons{};
};

class IRuntimeControlSurface
{
  public:
    virtual ~IRuntimeControlSurface() = default;

    [[nodiscard]] virtual RuntimeControlSnapshot getRuntimeControlSnapshot() const = 0;
    virtual bool requestOrderlyShutdown() = 0;
    virtual bool requestReboot() = 0;
};

} // namespace LumaLink
