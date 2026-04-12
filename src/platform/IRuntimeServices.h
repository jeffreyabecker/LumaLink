#pragma once

#include <memory>

#include "kernel/Tasks.h"
#include "platform/IRuntimeControlSurface.h"
#include "render/RenderCommandQueue.h"

namespace lumalink
{

class IRuntimeServices
{
  public:
    virtual ~IRuntimeServices() = default;

    virtual ITaskRuntime* taskRuntime() = 0;
    virtual IRuntimeControlSurface* runtimeControl() = 0;
    virtual std::unique_ptr<IRenderCommandQueue> createRenderCommandQueue() = 0;
};

} // namespace lumalink