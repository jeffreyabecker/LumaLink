#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "render/RenderSegmentState.h"

namespace lumalink
{

class Logger;

class RenderFrameRenderer
{
  public:
    using ShowOutputsFn = std::function<bool()>;
    using HasOutputsFn = std::function<bool()>;

    RenderFrameRenderer(std::map<std::string, RenderSegmentState>& runtimeSegments, bool& pendingOutputShow,
                        ShowOutputsFn showOutputs, HasOutputsFn hasOutputs, Logger* logger = nullptr);

     bool renderDueFrame(uint32_t tickIndex);
     bool lastOutputShowed() const { return lastOutputShowed_; }

  private:
    std::map<std::string, RenderSegmentState>& runtimeSegments_;
    bool& pendingOutputShow_;
    ShowOutputsFn showOutputs_;
    HasOutputsFn hasOutputs_;
    Logger* logger_ = nullptr;
    bool lastOutputShowed_ = false;
};

} // namespace lumalink
