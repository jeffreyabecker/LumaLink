#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "platform/native/NativeThreadSafeQueue.h"
#include "render/RenderCommandQueue.h"

namespace lumalink
{

using InMemoryRenderCommandQueue = NativeThreadSafeQueue<RenderCommandBatch>;

} // namespace lumalink

#endif // LUMALINK_PLATFORM_NATIVE
