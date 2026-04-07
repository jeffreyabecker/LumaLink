#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "kernel/RenderingManager.h"
#include "module/OutputTypeDescriptor.h"
#include <LumaLinkHttp.h>
#include "render/OutputFactory.h"

namespace lumalink::http_rendering_serialization
{

static constexpr uint32_t HttpApiSchemaVersion = 1;
static constexpr uint32_t RenderingCapabilityVersion = 1;

[[nodiscard]] lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status,
                                                                   JsonDocument&& body);
[[nodiscard]] lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status,
                                                            std::string code, std::string message);
[[nodiscard]] lumalink::http::handlers::HandlerResult
mutationResponse(std::string_view outcome, uint32_t stateVersion,
                 std::optional<uint32_t> previousStateVersion = std::nullopt);

[[nodiscard]] uint32_t effectiveStateVersion(const RenderingManager& renderingManager);
[[nodiscard]] const OutputDefinition* findOutput(const RenderingManager& renderingManager, std::string_view outputKey);
[[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinition(const RenderingManager& renderingManager,
                                                                   std::string_view segmentKey);
[[nodiscard]] const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                                       std::string_view segmentKey);
[[nodiscard]] bool isSegmentKeyAllowed(const RenderingManager& renderingManager, std::string_view segmentKey);
[[nodiscard]] std::optional<uint32_t> parseUint32(std::string_view value);

[[nodiscard]] bool parseNamedValue(const JsonObjectConst& json, RenderEffectParameterDto& value);
[[nodiscard]] bool parseEffectStage(const JsonObjectConst& json, ConfiguredRenderEffectStage& stage);
[[nodiscard]] bool parseOutputDefinitionRequest(const JsonDocument& body, OutputDefinition& output, std::string& error);
[[nodiscard]] bool parseSegmentDefinitionRequest(const JsonDocument& body, SegmentDefinitionConfig& segment,
                                                 std::string& error);
[[nodiscard]] bool parseDisplayColorsRequest(const JsonDocument& body, std::vector<lw::Color>& colors,
                                             std::string& error);

void writeOutputDefinition(JsonObject json, const OutputDefinition& output);
void writeSegmentDefinition(JsonObject json, const SegmentDefinitionConfig& segment);
void writeSegmentState(JsonObject json, const ConfiguredRenderSegmentState& segment);
[[nodiscard]] JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory);

} // namespace lumalink::http_rendering_serialization