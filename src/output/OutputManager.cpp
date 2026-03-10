#include "output/OutputManager.h"

#include "config/HardwareConfig.h"

namespace PicoLED
{

namespace
{

constexpr const char* HardwareModuleName = "hardware";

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

    initialized_ = reconfigureFromHardwareConfig();
    return initialized_;
}

bool OutputManager::ready() const
{
    return initialized_;
}

bool OutputManager::reconfigureFromHardwareConfig()
{
    const HardwareConfig hardwareConfig = configurationManager_.read<HardwareConfig>(HardwareModuleName);
    OutputBuildResult candidate = OutputFactory::build(hardwareConfig);
    if (!candidate.ok())
    {
        return false;
    }

    return adoptBuildResult(std::move(candidate));
}

bool OutputManager::adoptBuildResult(OutputBuildResult buildResult)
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

std::span<const OutputSurfaceMapping> OutputManager::mappings() const
{
    if (!resolver_)
    {
        return std::span<const OutputSurfaceMapping>{};
    }

    return resolver_->mappings();
}

std::optional<lw::PixelView<OutputSurfaceColor>> OutputManager::pixelsForOutputRange(std::string_view key,
                                                                                     uint32_t start, uint32_t length)
{
    if (!resolver_)
    {
        ++telemetry_.mappingMissTotal;
        return std::nullopt;
    }

    std::optional<lw::PixelView<OutputSurfaceColor>> pixels = resolver_->pixelsForOutputRange(key, start, length);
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
    resolver_ = std::make_unique<OutputRangeResolver>(buildResult_);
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