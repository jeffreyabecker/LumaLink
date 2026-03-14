#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "ColorTypes.h"
#include "config/OutputsConfig.h"
#include "config/PaletteConfig.h"
#include "config/SegmentConfig.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

enum class RenderCommandType : uint8_t
{
    AddOutput,
    DeleteOutput,
    AddSegment,
    DeleteSegment,
    SetSegmentRenderMode,
    SetSegmentPalette,
    SetSegmentEffect,
    SetSegmentEffectParameters,
    SetSegmentDisplay,
    SyncPaletteStates,
    SyncEffectStates,
};

class RenderCommand
{
  public:
    virtual ~RenderCommand() = 0;

    [[nodiscard]] RenderCommandType typeCode() const { return typeCode_; }

  protected:
    explicit RenderCommand(const RenderCommandType typeCode) : typeCode_(typeCode) {}

  private:
    RenderCommandType typeCode_;
};

inline RenderCommand::~RenderCommand() = default;

using RenderCommandPtr = std::unique_ptr<RenderCommand>;
using RenderCommandBatch = std::vector<RenderCommandPtr>;

class AddOutputRenderCommand final : public RenderCommand
{
  public:
    AddOutputRenderCommand() : RenderCommand(RenderCommandType::AddOutput) {}

    explicit AddOutputRenderCommand(OutputConfig outputConfig, const uint32_t outputGeneration = 0,
                                    const uint32_t mappingGeneration = 0)
        : RenderCommand(RenderCommandType::AddOutput), outputConfig(std::move(outputConfig)),
          outputGeneration(outputGeneration), mappingGeneration(mappingGeneration)
    {
    }

    OutputConfig outputConfig{};
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
};

class DeleteOutputRenderCommand final : public RenderCommand
{
  public:
    DeleteOutputRenderCommand() : RenderCommand(RenderCommandType::DeleteOutput) {}

    explicit DeleteOutputRenderCommand(std::string outputKey, const uint32_t outputGeneration = 0,
                                       const uint32_t mappingGeneration = 0)
        : RenderCommand(RenderCommandType::DeleteOutput), outputKey(std::move(outputKey)),
          outputGeneration(outputGeneration), mappingGeneration(mappingGeneration)
    {
    }

    std::string outputKey{};
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
};

class AddSegmentRenderCommand final : public RenderCommand
{
  public:
    AddSegmentRenderCommand() : RenderCommand(RenderCommandType::AddSegment) {}

    AddSegmentRenderCommand(ConfiguredRenderSegmentState configuredSegment,
                            std::optional<SegmentDefinitionConfig> segmentDefinition = std::nullopt,
                            const uint32_t mappingGeneration = 0)
        : RenderCommand(RenderCommandType::AddSegment), configuredSegment(std::move(configuredSegment)),
          segmentDefinition(std::move(segmentDefinition)), mappingGeneration(mappingGeneration)
    {
    }

    ConfiguredRenderSegmentState configuredSegment{};
    std::optional<SegmentDefinitionConfig> segmentDefinition{};
    uint32_t mappingGeneration = 0;
};

class DeleteSegmentRenderCommand final : public RenderCommand
{
  public:
    DeleteSegmentRenderCommand() : RenderCommand(RenderCommandType::DeleteSegment) {}

    explicit DeleteSegmentRenderCommand(std::string segmentKey, const uint32_t mappingGeneration = 0)
        : RenderCommand(RenderCommandType::DeleteSegment), segmentKey(std::move(segmentKey)),
          mappingGeneration(mappingGeneration)
    {
    }

    std::string segmentKey{};
    uint32_t mappingGeneration = 0;
};

class SetSegmentRenderModeRenderCommand final : public RenderCommand
{
  public:
    SetSegmentRenderModeRenderCommand() : RenderCommand(RenderCommandType::SetSegmentRenderMode) {}

    SetSegmentRenderModeRenderCommand(std::string segmentKey, const SegmentRenderMode renderMode)
        : RenderCommand(RenderCommandType::SetSegmentRenderMode), segmentKey(std::move(segmentKey)),
          renderMode(renderMode)
    {
    }

    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
};

class SetSegmentPaletteRenderCommand final : public RenderCommand
{
  public:
    SetSegmentPaletteRenderCommand() : RenderCommand(RenderCommandType::SetSegmentPalette) {}

    SetSegmentPaletteRenderCommand(std::string segmentKey, PaletteSourceConfig paletteSource)
        : RenderCommand(RenderCommandType::SetSegmentPalette), segmentKey(std::move(segmentKey)),
          paletteSource(std::move(paletteSource))
    {
    }

    std::string segmentKey{};
    PaletteSourceConfig paletteSource{};
};

class SetSegmentEffectRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEffectRenderCommand() : RenderCommand(RenderCommandType::SetSegmentEffect) {}

    SetSegmentEffectRenderCommand(std::string segmentKey, std::string effectId)
        : RenderCommand(RenderCommandType::SetSegmentEffect), segmentKey(std::move(segmentKey)),
          effectId(std::move(effectId))
    {
    }

    std::string segmentKey{};
    std::string effectId{};
};

class SetSegmentEffectParametersRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEffectParametersRenderCommand() : RenderCommand(RenderCommandType::SetSegmentEffectParameters) {}

    SetSegmentEffectParametersRenderCommand(std::string segmentKey,
                                            std::vector<RenderEffectParameterDto> effectParameters)
        : RenderCommand(RenderCommandType::SetSegmentEffectParameters), segmentKey(std::move(segmentKey)),
          effectParameters(std::move(effectParameters))
    {
    }

    std::string segmentKey{};
    std::vector<RenderEffectParameterDto> effectParameters{};
};

class SetSegmentDisplayRenderCommand final : public RenderCommand
{
  public:
    SetSegmentDisplayRenderCommand() : RenderCommand(RenderCommandType::SetSegmentDisplay) {}

    SetSegmentDisplayRenderCommand(std::string segmentKey, std::vector<Color> colors)
        : RenderCommand(RenderCommandType::SetSegmentDisplay), segmentKey(std::move(segmentKey)),
          colors(std::move(colors))
    {
    }

    std::string segmentKey{};
    std::vector<Color> colors{};
};

class SyncPaletteStatesRenderCommand final : public RenderCommand
{
  public:
    SyncPaletteStatesRenderCommand() : RenderCommand(RenderCommandType::SyncPaletteStates) {}
};

class SyncEffectStatesRenderCommand final : public RenderCommand
{
  public:
    SyncEffectStatesRenderCommand() : RenderCommand(RenderCommandType::SyncEffectStates) {}
};

} // namespace PicoLED