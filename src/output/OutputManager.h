#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"
#include "output/OutputFactory.h"
#include "output/OutputMapping.h"

namespace PicoLED
{

#ifndef PICOLED_OUTPUT_BUSY_SKIP_BUDGET
#define PICOLED_OUTPUT_BUSY_SKIP_BUDGET 3
#endif
static constexpr uint32_t OutputBusySkipBudget = PICOLED_OUTPUT_BUSY_SKIP_BUDGET;

struct OutputTelemetrySnapshot
{
    uint32_t outputsTotal = 0;
    uint32_t outputsAddressableTotal = 0;
    uint32_t showCallsTotal = 0;
    uint32_t showSkippedBusyTotal = 0;
    uint32_t mappingMissTotal = 0;
    uint32_t busyWarningTotal = 0;
};

class OutputManager
{
  public:
    explicit OutputManager(ConfigurationManager& configurationManager);

    bool begin();
    [[nodiscard]] bool ready() const;
    bool reconfigureFromOutputsConfig();
    bool adoptOutputsBuildResult(OutputBuildResult buildResult);
    bool show();

    [[nodiscard]] bool isAnyOutputBusy() const;
    [[nodiscard]] std::span<const std::string_view> segmentKeys() const;
    [[nodiscard]] std::optional<lw::PixelView<OutputSurfaceColor>> pixelsForSegment(std::string_view key);
    [[nodiscard]] const OutputBuildResult& outputs() const;
    [[nodiscard]] OutputTelemetrySnapshot telemetry() const;
    [[nodiscard]] uint32_t renderAppliedStateVersion() const;

  private:
    void rebuildResolver();
    void refreshTotals();

    ConfigurationManager& configurationManager_;
    OutputBuildResult buildResult_{};
    std::unique_ptr<OutputRangeResolver> resolver_{};
    std::vector<uint32_t> consecutiveBusySkips_{};
    OutputTelemetrySnapshot telemetry_{};
    uint32_t renderAppliedStateVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED