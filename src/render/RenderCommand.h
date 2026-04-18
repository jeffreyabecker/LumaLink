#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "RenderingConfigs.h"
#include "render/SegmentRenderMode.h"

namespace lumalink
{

class RenderPipelineState;

class RenderCommand
{
  public:
    virtual ~RenderCommand() = 0;

    virtual std::string_view getName() const = 0;
    virtual bool applyTo(RenderPipelineState& state) const = 0;
};

inline RenderCommand::~RenderCommand() = default;

using RenderCommandPtr = std::unique_ptr<RenderCommand>;
using RenderCommandBatch = std::vector<RenderCommandPtr>;

class AddOutputRenderCommand final : public RenderCommand
{
  public:
    AddOutputRenderCommand() = default;

    AddOutputRenderCommand(std::string outputKeyValue, JsonDocument outputConfigValue)
        : outputKey(std::move(outputKeyValue)), outputConfig(std::move(outputConfigValue))
    {
    }

    std::string_view getName() const override { return "AddOutput"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string outputKey{};
    JsonDocument outputConfig{};
};

class DeleteOutputRenderCommand final : public RenderCommand
{
  public:
    DeleteOutputRenderCommand() = default;

    explicit DeleteOutputRenderCommand(std::string outputKey) : outputKey(std::move(outputKey))
    {
    }

    std::string_view getName() const override { return "DeleteOutput"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string outputKey{};
};

class AddSegmentRenderCommand final : public RenderCommand
{
  public:
    AddSegmentRenderCommand() = default;

    AddSegmentRenderCommand(ConfiguredRenderSegmentState configuredSegment,
                            std::optional<SegmentDefinitionConfig> segmentDefinition = std::nullopt)
        : configuredSegment(std::move(configuredSegment)), segmentDefinition(std::move(segmentDefinition))
    {
    }

    std::string_view getName() const override { return "AddSegment"; }
    bool applyTo(RenderPipelineState& state) const override;

    ConfiguredRenderSegmentState configuredSegment{};
    std::optional<SegmentDefinitionConfig> segmentDefinition{};
};

class DeleteSegmentRenderCommand final : public RenderCommand
{
  public:
    DeleteSegmentRenderCommand() = default;

    explicit DeleteSegmentRenderCommand(std::string segmentKey) : segmentKey(std::move(segmentKey))
    {
    }

    std::string_view getName() const override { return "DeleteSegment"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
};

class SetGlobalLightStateRenderCommand final : public RenderCommand
{
  public:
    SetGlobalLightStateRenderCommand() = default;

    explicit SetGlobalLightStateRenderCommand(const bool enabled) : enabled(enabled)
    {
    }

    std::string_view getName() const override { return "SetGlobalLightState"; }
    bool applyTo(RenderPipelineState& state) const override;

    bool enabled = true;
};

class SetGlobalBrightnessRenderCommand final : public RenderCommand
{
  public:
    SetGlobalBrightnessRenderCommand() = default;

    explicit SetGlobalBrightnessRenderCommand(const lw::Color::ComponentType brightness) : brightness(brightness)
    {
    }

    std::string_view getName() const override { return "SetGlobalBrightness"; }
    bool applyTo(RenderPipelineState& state) const override;

    lw::Color::ComponentType brightness = lw::Color::MaxComponent;
};

class SetSegmentRenderModeRenderCommand final : public RenderCommand
{
  public:
    SetSegmentRenderModeRenderCommand() = default;

    SetSegmentRenderModeRenderCommand(std::string segmentKey, const SegmentRenderMode renderMode)
        : segmentKey(std::move(segmentKey)), renderMode(renderMode)
    {
    }

    std::string_view getName() const override { return "SetSegmentRenderMode"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
};

class SetSegmentEnabledRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEnabledRenderCommand() = default;

    SetSegmentEnabledRenderCommand(std::string segmentKey, const bool enabled)
        : segmentKey(std::move(segmentKey)), enabled(enabled)
    {
    }

    std::string_view getName() const override { return "SetSegmentEnabled"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    bool enabled = true;
};

class SetSegmentPaletteRenderCommand final : public RenderCommand
{
  public:
    SetSegmentPaletteRenderCommand() = default;

    SetSegmentPaletteRenderCommand(std::string segmentKey, std::string paletteSource,
                                   JsonDocument paletteParameters = render::makeEmptyJsonObjectDocument())
        : segmentKey(std::move(segmentKey)), paletteSource(std::move(paletteSource)),
          paletteParameters(std::move(paletteParameters))
    {
    }

    std::string_view getName() const override { return "SetSegmentPalette"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    std::string paletteSource{};
    JsonDocument paletteParameters = render::makeEmptyJsonObjectDocument();
};

class SetSegmentEffectStageRenderCommand final : public RenderCommand
{
  public:
    SetSegmentEffectStageRenderCommand() = default;

    SetSegmentEffectStageRenderCommand(std::string segmentKey, const uint32_t stageIndex,
                                       ConfiguredRenderEffectStage effectStage)
        : segmentKey(std::move(segmentKey)), stageIndex(stageIndex), effectStage(std::move(effectStage))
    {
    }

    std::string_view getName() const override { return "SetSegmentEffectStage"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    uint32_t stageIndex = 0;
    ConfiguredRenderEffectStage effectStage{};
};

class DeleteSegmentEffectStageRenderCommand final : public RenderCommand
{
  public:
    DeleteSegmentEffectStageRenderCommand() = default;

    DeleteSegmentEffectStageRenderCommand(std::string segmentKey, const uint32_t stageIndex)
        : segmentKey(std::move(segmentKey)), stageIndex(stageIndex)
    {
    }

    std::string_view getName() const override { return "DeleteSegmentEffectStage"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    uint32_t stageIndex = 0;
};

class SetSegmentDisplayRenderCommand final : public RenderCommand
{
  public:
    SetSegmentDisplayRenderCommand() = default;

    SetSegmentDisplayRenderCommand(std::string segmentKey, std::vector<lw::Color> colors)
        : segmentKey(std::move(segmentKey)), colors(std::move(colors))
    {
    }

    std::string_view getName() const override { return "SetSegmentDisplay"; }
    bool applyTo(RenderPipelineState& state) const override;

    std::string segmentKey{};
    std::vector<lw::Color> colors{};
};

} // namespace lumalink
