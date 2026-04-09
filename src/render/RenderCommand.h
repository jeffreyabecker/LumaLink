#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "config/RenderingConfigs.h"
#include "kernel/PaletteCatalogStore.h"
#include "render/RenderStateTypes.h"
#include "util/Json.h"

namespace lumalink
{

enum class RenderCommandType : uint8_t
{
    AddOutput,
    DeleteOutput,
    AddSegment,
    DeleteSegment,
    SetGlobalLightState,
    SetGlobalBrightness,
    SetSegmentEnabled,
    SetSegmentRenderMode,
    SetSegmentPalette,
    SetSegmentEffectStage,
    DeleteSegmentEffectStage,
    SetSegmentDisplay,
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

    AddOutputRenderCommand(std::string outputKeyValue, JsonDocument outputConfigValue)
        : RenderCommand(RenderCommandType::AddOutput), outputKey(std::move(outputKeyValue)),
          outputConfig(std::move(outputConfigValue))
    {
    }

    std::string outputKey{};
    JsonDocument outputConfig{};
};

class DeleteOutputRenderCommand final : public RenderCommand
{
  public:
    DeleteOutputRenderCommand() : RenderCommand(RenderCommandType::DeleteOutput) {}

    explicit DeleteOutputRenderCommand(std::string outputKey)
        : RenderCommand(RenderCommandType::DeleteOutput), outputKey(std::move(outputKey))
    {
    }

    std::string outputKey{};
};

class AddSegmentRenderCommand final : public RenderCommand
{
  public:
    AddSegmentRenderCommand() : RenderCommand(RenderCommandType::AddSegment) {}

    AddSegmentRenderCommand(ConfiguredRenderSegmentState configuredSegment,
                            std::optional<SegmentDefinitionConfig> segmentDefinition = std::nullopt)
        : RenderCommand(RenderCommandType::AddSegment), configuredSegment(std::move(configuredSegment)),
          segmentDefinition(std::move(segmentDefinition))
    {
    }

    ConfiguredRenderSegmentState configuredSegment{};
    std::optional<SegmentDefinitionConfig> segmentDefinition{};
};

class DeleteSegmentRenderCommand final : public RenderCommand
{
  public:
    DeleteSegmentRenderCommand() : RenderCommand(RenderCommandType::DeleteSegment) {}

    explicit DeleteSegmentRenderCommand(std::string segmentKey)
        : RenderCommand(RenderCommandType::DeleteSegment), segmentKey(std::move(segmentKey))
    {
    }

    std::string segmentKey{};
};

class SetGlobalLightStateRenderCommand final : public RenderCommand
{
  public:
    SetGlobalLightStateRenderCommand() : RenderCommand(RenderCommandType::SetGlobalLightState) {}

    explicit SetGlobalLightStateRenderCommand(const bool enabled)
        : RenderCommand(RenderCommandType::SetGlobalLightState), enabled(enabled)
    {
    }

    bool enabled = true;
};

class SetGlobalBrightnessRenderCommand final : public RenderCommand
{
  public:
    SetGlobalBrightnessRenderCommand() : RenderCommand(RenderCommandType::SetGlobalBrightness) {}

    explicit SetGlobalBrightnessRenderCommand(const lw::Color::ComponentType brightness)
        : RenderCommand(RenderCommandType::SetGlobalBrightness), brightness(brightness)
    {
    }

    lw::Color::ComponentType brightness = lw::Color::MaxComponent;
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

class SetSegmentEnabledRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEnabledRenderCommand() : RenderCommand(RenderCommandType::SetSegmentEnabled) {}

    SetSegmentEnabledRenderCommand(std::string segmentKey, const bool enabled)
        : RenderCommand(RenderCommandType::SetSegmentEnabled), segmentKey(std::move(segmentKey)), enabled(enabled)
    {
    }

    std::string segmentKey{};
    bool enabled = true;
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

    SetSegmentDisplayRenderCommand(std::string segmentKey, std::vector<lw::Color> colors)
        : RenderCommand(RenderCommandType::SetSegmentDisplay), segmentKey(std::move(segmentKey)),
          colors(std::move(colors))
    {
    }

    std::string segmentKey{};
    std::vector<lw::Color> colors{};
};

} // namespace lumalink