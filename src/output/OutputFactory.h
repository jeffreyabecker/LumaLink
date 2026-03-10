#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "colors/Color.h"
#include "config/HardwareConfig.h"
#include "core/IPixelBus.h"
#include "core/PixelView.h"

namespace PicoLED
{

class OutputRuntime;

using OutputSurfaceColor = lw::Rgbcw16Color;

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

struct OutputIssue
{
    std::string key;
    std::string code;
    std::string message;
};

struct OutputValidationResult
{
    std::vector<OutputIssue> issues;

    [[nodiscard]] bool ok() const;
    void addIssue(std::string_view key, std::string_view code, std::string_view message);
};

struct OutputDescriptor
{
    OutputKind kind = OutputKind::Strip;
    std::string key;
    bool enabled = true;
    std::string type;
    uint32_t length = 0;
    bool reversed = false;
    bool invertedOutput = false;
    bool invertGamma = false;
    std::string gammaMethod;
    std::string autoWhiteLevel;
    std::string colorOrder;
    std::string protocolColorModel;
    OneWireTimingConfig timing{};
    bool idleHigh = false;
    std::vector<uint8_t> pins;
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz;
    std::string driver = "pwm";
    std::string providerId;
    LightChannelPinMap channelPins;
    bool pixelBacked = false;
    std::vector<std::string> members;
    std::string topology;

    [[nodiscard]] bool isAddressable() const;
    [[nodiscard]] uint32_t addressableLength() const;
};

struct BuiltOutput
{
    OutputDescriptor descriptor;
    std::unique_ptr<OutputRuntime> output;

    BuiltOutput();
    static BuiltOutput fromBus(OutputDescriptor descriptor, std::unique_ptr<lw::IPixelBus<OutputSurfaceColor>> bus);
    BuiltOutput(BuiltOutput&& other) noexcept;
    BuiltOutput& operator=(BuiltOutput&& other) noexcept;
    ~BuiltOutput();

    BuiltOutput(const BuiltOutput&) = delete;
    BuiltOutput& operator=(const BuiltOutput&) = delete;

    [[nodiscard]] bool isAddressable() const;
    [[nodiscard]] uint32_t addressableLength() const;
    [[nodiscard]] bool isReadyToUpdate() const;
    void show();
    [[nodiscard]] lw::PixelView<OutputSurfaceColor>* pixelsOrNull();
    [[nodiscard]] const lw::PixelView<OutputSurfaceColor>* pixelsOrNull() const;
};

struct OutputBuildResult
{
    std::vector<BuiltOutput> outputs;
    std::vector<OutputIssue> issues;

    [[nodiscard]] bool ok() const;
    [[nodiscard]] const BuiltOutput* findByKey(std::string_view key) const;
    [[nodiscard]] BuiltOutput* findByKey(std::string_view key);
};

class OutputFactory
{
  public:
    [[nodiscard]] static std::vector<OutputDescriptor> descriptorsFromHardwareConfig(const HardwareConfig& config);
    [[nodiscard]] static OutputValidationResult validate(const HardwareConfig& config);
    [[nodiscard]] static OutputValidationResult validate(std::span<const OutputDescriptor> descriptors);
    [[nodiscard]] static OutputBuildResult build(const HardwareConfig& config);
    [[nodiscard]] static OutputBuildResult build(std::span<const OutputDescriptor> descriptors);
};

} // namespace PicoLED