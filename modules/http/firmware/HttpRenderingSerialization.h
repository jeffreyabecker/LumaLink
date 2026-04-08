#pragma once

#include <string>
#include <string_view>

#include "modules/http/firmware/HttpRenderingJsonSpecs.h"
#include "kernel/RenderingManager.h"
#include "module/OutputTypeDescriptor.h"
#include <LumaLinkHttp.h>
#include "render/OutputFactory.h"

namespace lumalink::http_rendering_serialization
{

static constexpr uint32_t HttpApiSchemaVersion = 1;
static constexpr uint32_t RenderingCapabilityVersion = 1;

[[nodiscard]] uint32_t effectiveStateVersion(const RenderingManager& renderingManager);
[[nodiscard]] const OutputDefinition* findOutput(const RenderingManager& renderingManager, std::string_view outputKey);
[[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinition(const RenderingManager& renderingManager,
                                                                   std::string_view segmentKey);
[[nodiscard]] const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                                       std::string_view segmentKey);
[[nodiscard]] bool isSegmentKeyAllowed(const RenderingManager& renderingManager, std::string_view segmentKey);

[[nodiscard]] bool parseOutputDefinitionRequest(const JsonDocument& body, OutputDefinition& output, std::string& error);

[[nodiscard]] http_rendering_json::OutputDefinitionView makeOutputDefinitionView(const OutputDefinition& output,
                                                                                 JsonDocument& configDocument);

[[nodiscard]] JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory);

} // namespace lumalink::http_rendering_serialization