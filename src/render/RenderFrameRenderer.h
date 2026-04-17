#pragma once

#include <cstdint>
#include <functional>

#include "render/RenderPipelineState.h"

namespace lumalink
{

class Logger;

class RenderFrameRenderer
{
  public:
    using ShowOutputsFn = std::function<bool()>;

    RenderFrameRenderer(RenderPipelineState& state, ShowOutputsFn showOutputs, Logger* logger = nullptr);

     bool renderDueFrame(uint32_t tickIndex);
     bool lastOutputShowed() const { return lastOutputShowed_; }

  private:
    RenderPipelineState& state_;
    ShowOutputsFn showOutputs_;
    Logger* logger_ = nullptr;
    bool lastOutputShowed_ = false;
};

} // namespace lumalink
