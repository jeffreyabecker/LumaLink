#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "render/OutputDescriptor.h"
#include "render/PaletteDefinitions.h"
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
  SetSegmentEffectStage,
  DeleteSegmentEffectStage,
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

    explicit AddOutputRenderCommand(OutputDescriptor outputDescriptor, const uint32_t outputGeneration = 0,
                                    const uint32_t mappingGeneration = 0)
        : RenderCommand(RenderCommandType::AddOutput), outputDescriptor(std::move(outputDescriptor)),
          outputGeneration(outputGeneration), mappingGeneration(mappingGeneration)
    {
    }

    OutputDescriptor outputDescriptor{};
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

    SetSegmentPaletteRenderCommand(std::string segmentKey, std::string paletteSource,
                                   std::vector<RenderPaletteParameterDto> paletteParameters = {})
        : RenderCommand(RenderCommandType::SetSegmentPalette), segmentKey(std::move(segmentKey)),
          paletteSource(std::move(paletteSource)), paletteParameters(std::move(paletteParameters))
    {
    }

    std::string segmentKey{};
    std::string paletteSource{};
    std::vector<RenderPaletteParameterDto> paletteParameters{};
};

class SetSegmentEffectStageRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEffectStageRenderCommand() : RenderCommand(RenderCommandType::SetSegmentEffectStage) {}

    SetSegmentEffectStageRenderCommand(std::string segmentKey, const uint32_t stageIndex,
                                       ConfiguredRenderEffectStage effectStage)
        : RenderCommand(RenderCommandType::SetSegmentEffectStage), segmentKey(std::move(segmentKey)),
          stageIndex(stageIndex), effectStage(std::move(effectStage))
    {
    }

    std::string segmentKey{};
    uint32_t stageIndex = 0;
    ConfiguredRenderEffectStage effectStage{};
};

class DeleteSegmentEffectStageRenderCommand final : public RenderCommand
{
  public:
    DeleteSegmentEffectStageRenderCommand() : RenderCommand(RenderCommandType::DeleteSegmentEffectStage) {}

    DeleteSegmentEffectStageRenderCommand(std::string segmentKey, const uint32_t stageIndex)
        : RenderCommand(RenderCommandType::DeleteSegmentEffectStage), segmentKey(std::move(segmentKey)),
          stageIndex(stageIndex)
    {
    }

    std::string segmentKey{};
    uint32_t stageIndex = 0;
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