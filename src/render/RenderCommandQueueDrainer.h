#pragma once

#include <functional>

#include "kernel/ThreadSafeQueue.h"
#include "render/RenderCommand.h"

namespace lumalink
{

class RenderCommandQueueDrainer
{
  public:
    using ApplyCommandFn = std::function<bool(const RenderCommand&)>;

    RenderCommandQueueDrainer(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue, ApplyCommandFn applyCommand);

     bool drain();

  private:
    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    ApplyCommandFn applyCommand_;
};

} // namespace lumalink
