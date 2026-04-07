#pragma once

#include <functional>

#include "render/RenderCommandQueue.h"

namespace lumalink
{

class RenderCommandQueueDrainer
{
  public:
    using ApplyCommandFn = std::function<bool(const RenderCommand&)>;

    RenderCommandQueueDrainer(IRenderCommandQueue& renderCommandQueue, ApplyCommandFn applyCommand);

    [[nodiscard]] bool drain();

  private:
    IRenderCommandQueue& renderCommandQueue_;
    ApplyCommandFn applyCommand_;
};

} // namespace lumalink
