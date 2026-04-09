#pragma once

#include <string>
#include <string_view>

#include "kernel/RenderingManager.h"
#include "module/OutputTypeDescriptor.h"
#include "module/OutputTypeDescriptorJsonSpecs.h"
#include <LumaLinkHttp.h>
#include "render/OutputFactory.h"

namespace lumalink::module::http::rendering_serialization
{

static constexpr uint32_t ApiSchemaVersion = 1;
static constexpr uint32_t RenderingCapabilityVersion = 1;

[[nodiscard]] uint32_t effectiveStateVersion(const RenderingManager& renderingManager);
[[nodiscard]] const OutputDefinition* findOutput(const RenderingManager& renderingManager, std::string_view outputKey);
[[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinition(const RenderingManager& renderingManager,
                                                                   std::string_view segmentKey);
[[nodiscard]] const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                                       std::string_view segmentKey);
[[nodiscard]] bool isSegmentKeyAllowed(const RenderingManager& renderingManager, std::string_view segmentKey);

[[nodiscard]] JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory);

} // namespace lumalink::module::http::rendering_serialization