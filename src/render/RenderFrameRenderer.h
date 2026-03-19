#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "render/RenderSegmentState.h"

namespace PicoLED
{

class RenderFrameRenderer
{
  public:
    using ShowOutputsFn = std::function<bool()>;
    using HasOutputsFn = std::function<bool()>;

    RenderFrameRenderer(std::map<std::string, RenderSegmentState>& runtimeSegments, bool& pendingOutputShow,
                        uint32_t cadenceQuantumMs, ShowOutputsFn showOutputs, HasOutputsFn hasOutputs);

    [[nodiscard]] bool renderDueFrame(uint32_t cadenceIndex);

  private:
    std::map<std::string, RenderSegmentState>& runtimeSegments_;
    bool& pendingOutputShow_;
    uint32_t cadenceQuantumMs_;
    ShowOutputsFn showOutputs_;
    HasOutputsFn hasOutputs_;
};

} // namespace PicoLED
