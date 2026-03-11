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

class OutputManager;

class SegmentBinding
{
  public:
    SegmentBinding() = default;
    SegmentBinding(OutputManager& outputManager, std::string_view selectedSegmentKey)
        : outputManager_(&outputManager), selectedSegmentKey_(selectedSegmentKey)
    {
    }

    void setSelectedSegmentKey(std::string_view segmentKey)
    {
        selectedSegmentKey_ = std::string(segmentKey);
        resolvedSegment_.reset();
        lastOutputStateVersion_ = 0;
    }

    [[nodiscard]] std::string_view selectedSegmentKey() const { return selectedSegmentKey_; }

    [[nodiscard]] std::string_view resolvedSegmentKey() const
    {
        return resolvedSegment_.has_value() ? std::string_view(resolvedSegment_->key) : std::string_view{};
    }

    [[nodiscard]] bool available()
    {
        sync();
        return resolvedSegment_.has_value();
    }

    [[nodiscard]] uint32_t logicalLength()
    {
        sync();
        return resolvedSegment_.has_value() ? resolvedSegment_->logicalLength : 0;
    }

    [[nodiscard]] std::optional<lw::PixelView<OutputSurfaceColor>> pixels();

  private:
    void sync();

    OutputManager* outputManager_ = nullptr;
    std::string selectedSegmentKey_{};
    std::optional<SegmentSurfaceMapping> resolvedSegment_{};
    uint32_t lastOutputStateVersion_ = 0;
};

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
    bool reconfigureFromHardwareConfig();
    bool adoptBuildResult(OutputBuildResult buildResult);
    bool show();

    [[nodiscard]] bool isAnyOutputBusy() const;
    [[nodiscard]] SegmentBinding bindSegment(std::string_view key);
    [[nodiscard]] std::span<const SegmentSurfaceMapping> segments() const;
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

inline void SegmentBinding::sync()
{
    if (outputManager_ == nullptr)
    {
        resolvedSegment_.reset();
        return;
    }

    const uint32_t currentVersion = outputManager_->renderAppliedStateVersion();
    if (currentVersion == lastOutputStateVersion_ && (resolvedSegment_.has_value() || !selectedSegmentKey_.empty()))
    {
        return;
    }

    resolvedSegment_.reset();
    for (const SegmentSurfaceMapping& segment : outputManager_->segments())
    {
        if (segment.key == selectedSegmentKey_)
        {
            resolvedSegment_ = segment;
            break;
        }
    }

    lastOutputStateVersion_ = currentVersion;
}

inline std::optional<lw::PixelView<OutputSurfaceColor>> SegmentBinding::pixels()
{
    sync();
    if (outputManager_ == nullptr)
    {
        return std::nullopt;
    }

    if (!resolvedSegment_.has_value())
    {
        return outputManager_->pixelsForSegment(selectedSegmentKey_);
    }

    return outputManager_->pixelsForSegment(resolvedSegment_->key);
}

} // namespace PicoLED