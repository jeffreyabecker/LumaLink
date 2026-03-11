#include "output/OutputManager.h"

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"

namespace PicoLED
{

namespace
{

constexpr const char* OutputsModuleName = "outputs";
constexpr const char* SegmentModuleName = "segments";

} // namespace

OutputManager::OutputManager(ConfigurationManager& configurationManager) : configurationManager_(configurationManager)
{
}

bool OutputManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    initialized_ = reconfigureFromOutputsConfig();
    return initialized_;
}

bool OutputManager::ready() const
{
    return initialized_;
}

bool OutputManager::reconfigureFromOutputsConfig()
{
    const OutputsConfig outputsConfig = configurationManager_.read<OutputsConfig>(OutputsModuleName);
    OutputBuildResult candidate = OutputFactory::build(outputsConfig);
    if (!candidate.ok())
    {
        return false;
    }

    return adoptOutputsBuildResult(std::move(candidate));
}

bool OutputManager::adoptOutputsBuildResult(OutputBuildResult buildResult)
{
    if (!buildResult.ok())
    {
        return false;
    }

    buildResult_ = std::move(buildResult);
    consecutiveBusySkips_.assign(buildResult_.outputs.size(), 0U);
    rebuildResolver();
    refreshTotals();
    ++renderAppliedStateVersion_;
    initialized_ = true;
    return true;
}

bool OutputManager::show()
{
    if (!initialized_)
    {
        return false;
    }

    for (std::size_t index = 0; index < buildResult_.outputs.size(); ++index)
    {
        BuiltOutput& output = buildResult_.outputs[index];
        if (!output.descriptor.enabled || !output.isAddressable())
        {
            consecutiveBusySkips_[index] = 0;
            continue;
        }

        if (!output.isReadyToUpdate())
        {
            ++telemetry_.showSkippedBusyTotal;
            ++consecutiveBusySkips_[index];
            if (consecutiveBusySkips_[index] == (OutputBusySkipBudget + 1U))
            {
                ++telemetry_.busyWarningTotal;
            }
            continue;
        }

        output.show();
        ++telemetry_.showCallsTotal;
        consecutiveBusySkips_[index] = 0;
    }

    return true;
}

bool OutputManager::isAnyOutputBusy() const
{
    for (const BuiltOutput& output : buildResult_.outputs)
    {
        if (output.descriptor.enabled && output.isAddressable() && !output.isReadyToUpdate())
        {
            return true;
        }
    }

    return false;
}

std::span<const std::string_view> OutputManager::segmentKeys() const
{
    if (!resolver_)
    {
        return std::span<const std::string_view>{};
    }

    return resolver_->segmentKeys();
}

std::optional<lw::PixelView<OutputSurfaceColor>> OutputManager::pixelsForSegment(std::string_view key)
{
    if (!resolver_)
    {
        ++telemetry_.mappingMissTotal;
        return std::nullopt;
    }

    std::optional<lw::PixelView<OutputSurfaceColor>> pixels = resolver_->pixelsForSegment(key);
    if (!pixels.has_value())
    {
        ++telemetry_.mappingMissTotal;
    }

    return pixels;
}

const OutputBuildResult& OutputManager::outputs() const
{
    return buildResult_;
}

OutputTelemetrySnapshot OutputManager::telemetry() const
{
    return telemetry_;
}

uint32_t OutputManager::renderAppliedStateVersion() const
{
    return renderAppliedStateVersion_;
}

void OutputManager::rebuildResolver()
{
    const SegmentConfig segmentConfig =
        configurationManager_.ready() ? configurationManager_.read<SegmentConfig>(SegmentModuleName) : SegmentConfig{};
    resolver_ = std::make_unique<OutputRangeResolver>(buildResult_, segmentConfig);
}

void OutputManager::refreshTotals()
{
    telemetry_.outputsTotal = static_cast<uint32_t>(buildResult_.outputs.size());
    telemetry_.outputsAddressableTotal = 0;

    for (const BuiltOutput& output : buildResult_.outputs)
    {
        if (output.isAddressable())
        {
            ++telemetry_.outputsAddressableTotal;
        }
    }
}

} // namespace PicoLED