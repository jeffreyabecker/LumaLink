#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "render/RenderSegmentState.h"

namespace LumaLink
{

class RenderFrameRenderer
{
  public:
    using ShowOutputsFn = std::function<bool()>;
    using HasOutputsFn = std::function<bool()>;

    RenderFrameRenderer(std::map<std::string, RenderSegmentState>& runtimeSegments, bool& pendingOutputShow,
                        ShowOutputsFn showOutputs, HasOutputsFn hasOutputs);

    [[nodiscard]] bool renderDueFrame(uint32_t tickIndex);
    [[nodiscard]] bool lastOutputShowed() const { return lastOutputShowed_; }

  private:
    std::map<std::string, RenderSegmentState>& runtimeSegments_;
    bool& pendingOutputShow_;
    ShowOutputsFn showOutputs_;
    HasOutputsFn hasOutputs_;
    bool lastOutputShowed_ = false;
};

} // namespace LumaLink
