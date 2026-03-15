#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"

namespace PicoLED
{

enum class OutputKind : uint8_t
{
    Strip,
    Light,
};

enum class OneWireCadence : uint8_t
{
    ThreeStep = 3,
    FourStep = 4,
};

struct OneWireTimingConfig
{
    uint32_t t0hNs = 400;
    uint32_t t0lNs = 850;
    uint32_t t1hNs = 800;
    uint32_t t1lNs = 450;
    uint32_t resetNs = 50000;
    OneWireCadence cadence = OneWireCadence::ThreeStep;
};

struct StripOutputConfig
{
    std::string key;
    bool enabled = true;
    std::string type = "Ws2812x";
    uint32_t length = 1;
    bool reversed = false;
    bool invertedOutput = false;
    bool invertGamma = false;
    std::string gammaMethod = "none";
    std::string autoWhiteLevel = "none";
    std::string colorOrder = "GRB";
    std::string protocolColorModel = "rgb";
    OneWireTimingConfig timing{};
    bool idleHigh = false;
    std::optional<uint8_t> pin;
    std::optional<std::array<uint8_t, 2>> pins;
    uint8_t pioUnit = 0;
    std::optional<uint32_t> frequencyKHz;
};

struct LightOutputConfig
{
    std::string key;
    bool enabled = true;
    std::string driver = "pwm";
    std::string providerId;
    std::map<char, uint8_t> channelPins;
    bool pixelBacked = false;
};

struct OutputConfig
{
    OutputKind kind = OutputKind::Strip;
    std::variant<StripOutputConfig, LightOutputConfig> value = StripOutputConfig{};

    OutputConfig() = default;
    OutputConfig(OutputKind kindValue, std::variant<StripOutputConfig, LightOutputConfig> valueValue)
        : kind(kindValue), value(std::move(valueValue))
    {
    }
};

struct OutputsConfig
{
    std::vector<OutputConfig> outputs;
};

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    std::vector<SegmentRunConfig> runs;
};

struct SegmentConfig
{
    std::vector<SegmentDefinitionConfig> segments;
};

using RenderStateConfigParameterValue = Render::EffectParameterValue;

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterConfig& other) const = default;
};

using RenderPaletteParameterConfig = RenderEffectParameterConfig;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    std::vector<RenderPaletteParameterConfig> paletteParameters;
    std::vector<RenderEffectStageConfig> effectStages;

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && paletteParameters == other.paletteParameters &&
               effectStages == other.effectStages;
    }
};

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

} // namespace PicoLED