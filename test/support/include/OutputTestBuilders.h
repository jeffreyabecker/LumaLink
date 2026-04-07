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
    using namespace lumalink::rendering_json::Detail;

    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json[OutputJsonKeys::Key] = options.key;
    if (!options.title.empty())
    {
        json[OutputJsonKeys::Title] = options.title;
    }
    json[OutputJsonKeys::Enabled] = true;
    json[OutputJsonKeys::Type] = options.type;
    json[OutputJsonKeys::Length] = options.length;
    json[OutputJsonKeys::InvertedOutput] = options.invertedOutput;
    json[OutputJsonKeys::ColorOrder] = options.colorOrder;
    json[OutputJsonKeys::ProtocolColorModel] = options.protocolColorModel;
    json[OutputJsonKeys::IdleHigh] = options.idleHigh;
    json[OutputJsonKeys::PioUnit] = options.pioUnit;

    JsonObject timing = json[OutputJsonKeys::Timing].to<JsonObject>();
    timing[OutputJsonKeys::T0hNs] = options.t0hNs;
    timing[OutputJsonKeys::T0lNs] = options.t0lNs;
    timing[OutputJsonKeys::T1hNs] = options.t1hNs;
    timing[OutputJsonKeys::T1lNs] = options.t1lNs;
    timing[OutputJsonKeys::ResetNs] = options.resetNs;
    timing[OutputJsonKeys::Cadence] = options.cadence;

    if (options.pin.has_value())
    {
        json[OutputJsonKeys::Pin] = *options.pin;
    }

    if (options.pins.has_value())
    {
        JsonArray pins = json[OutputJsonKeys::Pins].to<JsonArray>();
        pins.add((*options.pins)[0]);
        pins.add((*options.pins)[1]);
    }

    if (options.frequencyKHz.has_value())
    {
        json[OutputJsonKeys::FrequencyKHz] = *options.frequencyKHz;
    }

    return OutputDefinition(std::move(document));
}

[[nodiscard]] inline OutputDefinition makeLightOutputDefinition(const LightOutputOptions& options)
{
    using namespace lumalink::rendering_json::Detail;

    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json[OutputJsonKeys::Key] = options.key;
    if (!options.title.empty())
    {
        json[OutputJsonKeys::Title] = options.title;
    }
    json[OutputJsonKeys::Enabled] = true;
    json[OutputJsonKeys::Driver] = options.driver;

    JsonObject channelPins = json[OutputJsonKeys::ChannelPins].to<JsonObject>();
    for (const auto& [channel, pin] : options.channelPins)
    {
        const char normalized = static_cast<char>(std::tolower(static_cast<unsigned char>(channel)));
        char key[2] = {normalized, '\0'};
        channelPins[key] = pin;
    }

    return OutputDefinition(std::move(document));
}

} // namespace lumalink::test
