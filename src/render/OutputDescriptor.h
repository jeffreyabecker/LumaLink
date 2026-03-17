#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/RenderingConfigs.h"
#include "msgbus/MessageBusTypes.h"

namespace PicoLED
{

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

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
    std::map<char, uint8_t> channelPins;
    bool pixelBacked = false;
};

[[nodiscard]] std::string_view outputConfigKey(const OutputConfig& outputConfig);
[[nodiscard]] MessageDispatchResult<OutputDescriptor> makeOutputDescriptor(const OutputConfig& outputConfig);
[[nodiscard]] MessageDispatchResult<std::vector<OutputDescriptor>> makeOutputDescriptors(const OutputsConfig& config);

} // namespace PicoLED