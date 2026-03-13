#pragma once

#include <cstdint>

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

enum class RenderCommandKind : uint8_t
{
    ReplaceConfiguredState,
    SyncTopology,
};

struct RenderCommand
{
    RenderCommandKind kind = RenderCommandKind::ReplaceConfiguredState;
    OutputsConfig outputsConfig{};
    SegmentConfig segmentConfig{};
    ConfiguredRenderStateSnapshot configuredState{};
};

} // namespace PicoLED