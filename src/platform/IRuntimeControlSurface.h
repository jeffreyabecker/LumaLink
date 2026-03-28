#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace PicoLED
{

struct RuntimeControlSnapshot
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string lifecycleState;
    bool ready = false;
    bool degraded = false;
    std::vector<std::string> degradedReasons{};
};

class IRuntimeControlSurface
{
  public:
    virtual ~IRuntimeControlSurface() = default;

    [[nodiscard]] virtual RuntimeControlSnapshot getRuntimeControlSnapshot() const = 0;
    virtual bool requestOrderlyShutdown() = 0;
};

} // namespace PicoLED
