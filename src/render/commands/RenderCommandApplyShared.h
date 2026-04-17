#pragma once

#include <span>
#include <string>
#include <string_view>

#include "RenderingConfigs.h"
#include "render/RenderPipelineDependencies.h"
#include "render/RenderPipelineState.h"

namespace lumalink::render::commands
{

std::string_view renderModeName(SegmentRenderMode mode);
std::string makeFullRangeStopPaletteSource(std::string_view startColorHex, std::string_view endColorHex);
bool hasOverlappingRunWithinSegment(std::span<const SegmentRunConfig> existingRunsInSameSegment,
                                    const SegmentRunConfig& run);

RuntimePaletteHandle resolvePalette(RenderPipelineDependencies& dependencies, std::string_view paletteSource);
void applyPaletteParameters(RenderPipelineDependencies& dependencies, RuntimePaletteInterface* palette,
                            const JsonDocument& paletteParameters);
void applyEffectParameters(render::BaseEffect* effect, const JsonDocument& effectParameters);
render::BaseEffectPtr resolveEffect(RenderPipelineDependencies& dependencies, std::string_view effectId);
render::BaseEffectPtr makeEffectStageRuntime(RenderPipelineDependencies& dependencies,
                                             const ConfiguredRenderEffectStage& configuredStage);
void resetSegmentRuntime(RenderSegmentState& runtimeSegment);

} // namespace lumalink::render::commands
