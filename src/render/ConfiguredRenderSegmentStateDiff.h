#pragma once

#include "render/RenderCommand.h"

namespace lumalink
{

class ConfiguredRenderSegmentStateDiff
{
  public:
    static RenderCommandBatch diff(const ConfiguredRenderSegmentState& startWith,
                                   const ConfiguredRenderSegmentState& moveTo);
};

} // namespace lumalink