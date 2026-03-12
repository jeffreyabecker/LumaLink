#pragma once

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "kernel/ConfigurationManager.h"
#include "render/RenderState.h"

namespace PicoLED
{

class RenderingManager : public IConfiguredRenderStateSource
{
  public:
    explicit RenderingManager(ConfigurationManager& configurationManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] ConfiguredRenderStateSnapshot snapshot() const override;
    [[nodiscard]] const OutputsConfig& outputsConfig() const;
    [[nodiscard]] const SegmentConfig& segmentConfig() const;

    [[nodiscard]] bool upsertSegment(ConfiguredRenderSegmentState segment);
    [[nodiscard]] bool removeSegment(std::string_view segmentKey);
    [[nodiscard]] bool clear();
    [[nodiscard]] bool setSegmentEnabled(std::string_view segmentKey, bool enabled);
    [[nodiscard]] bool setSegmentPalette(std::string_view segmentKey, std::string paletteId);
    [[nodiscard]] bool setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters = {});
    [[nodiscard]] bool replaceOutputsConfig(OutputsConfig outputsConfig);
    [[nodiscard]] bool replaceSegmentConfig(SegmentConfig segmentConfig);
    [[nodiscard]] bool setTopologyGenerations(uint32_t outputGeneration, uint32_t mappingGeneration);

  private:
    ConfigurationManager& configurationManager_;
    OutputsConfig outputsConfig_{};
    SegmentConfig segmentConfig_{};
    ConfiguredRenderStateStore configuredState_{};
    uint32_t outputGeneration_ = 0;
    uint32_t mappingGeneration_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED