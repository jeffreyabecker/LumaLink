#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "kernel/RenderingManager.h"
#include "module/OutputTypeDescriptor.h"
#include "platform/HttpServerAdvancedCompat.h"
#include "render/OutputFactory.h"

namespace PicoLED::HttpRenderingSerialization
{

static constexpr uint32_t HttpApiSchemaVersion = 1;
static constexpr uint32_t RenderingCapabilityVersion = 1;

[[nodiscard]] HttpServerAdvanced::HandlerResult jsonResponse(HttpServerAdvanced::HttpStatus status,
                                                             JsonDocument&& body);
[[nodiscard]] HttpServerAdvanced::HandlerResult problemResponse(HttpServerAdvanced::HttpStatus status, std::string code,
                                                                std::string message);
[[nodiscard]] HttpServerAdvanced::HandlerResult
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
[[nodiscard]] bool parseDisplayColorsRequest(const JsonDocument& body, std::vector<Color>& colors, std::string& error);

void writeOutputDefinition(JsonObject json, const OutputDefinition& output);
void writeSegmentDefinition(JsonObject json, const SegmentDefinitionConfig& segment);
void writeSegmentState(JsonObject json, const ConfiguredRenderSegmentState& segment);
[[nodiscard]] JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory);

} // namespace PicoLED::HttpRenderingSerialization