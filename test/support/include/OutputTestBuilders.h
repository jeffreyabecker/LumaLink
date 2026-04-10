#pragma once

#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "config/RenderingConfigs.h"
#include "modules/outputs/firmware/DebugOnlyOutput.h"
#include "modules/outputs/firmware/platform/arduino/ClockedOutput.h"
#include "modules/outputs/firmware/platform/arduino/LightOutput.h"
#include "modules/outputs/firmware/platform/arduino/OneWireOutput.h"
#include "render/RenderingJsonSupport.h"

namespace lumalink::test
{

struct StripOutputOptions
{
    std::string key = "main";
    std::string title{};
    std::string type = "Ws2812x";
    uint32_t length = 1;
    std::optional<uint8_t> pin = 2;
    std::optional<std::array<uint8_t, 2>> pins = std::nullopt;
    std::string colorOrder = "GRB";
    std::string protocolColorModel = "rgb";
    uint32_t t0hNs = 400;
    uint32_t t0lNs = 850;
    uint32_t t1hNs = 800;
    uint32_t t1lNs = 450;
    uint32_t resetNs = 50000;
    uint8_t cadence = 3;
    bool idleHigh = false;
    bool invertedOutput = false;
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz = std::nullopt;
};

struct LightOutputOptions
{
    std::string key = "light";
    std::string title{};
    std::string driver = "pwm";
    std::vector<std::pair<char, uint8_t>> channelPins{};
};

[[nodiscard]] inline OutputDefinition makeStripOutputDefinition(const StripOutputOptions& options)
{
    OutputDefinition definition;
    definition.key = options.key;
    if (!options.title.empty())
    {
        definition.title = options.title;
    }
    definition.enabled = true;
    definition.length = options.length;
    definition.type = options.type;

    if (options.type == "debug-only")
    {
        DebugOnlyOutputVariant variant;
        definition.variant = variant;
        return definition;
    }

    if (options.type == "Ws2812x" || options.type == "Tm1829" || options.type == "Tm1814")
    {
        OneWireOutputVariant variant;
        variant.invertedOutput = options.invertedOutput;
        variant.colorOrder = options.colorOrder;
        variant.timing = TimingSettings{
            options.t0hNs,
            options.t0lNs,
            options.t1hNs,
            options.t1lNs,
            options.resetNs,
            options.cadence,
        };
        variant.idleHigh = options.idleHigh;
        variant.pin = options.pin.value_or(2);
        variant.pioUnit = options.pioUnit;
        variant.frequencyKHz = options.frequencyKHz;
        definition.variant = variant;
        return definition;
    }

    ClockedOutputVariant variant;
    if (options.pins.has_value())
    {
        variant.dataPin = static_cast<int>((*options.pins)[0]);
        variant.clockPin = static_cast<int>((*options.pins)[1]);
    }
    else if (options.pin.has_value())
    {
        variant.dataPin = static_cast<int>(*options.pin);
        variant.clockPin = static_cast<int>(*options.pin) + 1;
    }
    variant.pioUnit = static_cast<int>(options.pioUnit);
    variant.frequencyKHz = options.frequencyKHz;
    variant.invertedOutput = options.invertedOutput;
    variant.colorOrder = options.colorOrder;
    variant.protocolColorModel = options.protocolColorModel;
    definition.variant = variant;
    return definition;
}

[[nodiscard]] inline OutputDefinition makeLightOutputDefinition(const LightOutputOptions& options)
{
    OutputDefinition definition;
    definition.key = options.key;
    if (!options.title.empty())
    {
        definition.title = options.title;
    }
    definition.enabled = true;
    definition.type = options.driver;

    PwmLightOutputVariant variant;
    for (const auto& [channel, pin] : options.channelPins)
    {
        const char normalized = static_cast<char>(std::tolower(static_cast<unsigned char>(channel)));
        switch (normalized)
        {
            case 'r':
                variant.r = pin;
                break;
            case 'g':
                variant.g = pin;
                break;
            case 'b':
                variant.b = pin;
                break;
            case 'w':
                variant.w = pin;
                break;
            case 'c':
                variant.c = pin;
                break;
            default:
                break;
        }
    }

    definition.variant = variant;
    return definition;
}

} // namespace lumalink::test
