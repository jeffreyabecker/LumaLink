#pragma once

#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "msgbus/MsgBusJsonCodecSupport.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED::MsgBus::Rendering::Detail
{

using ::PicoLED::MsgBus::Detail::StaticSchemaString;

static constexpr auto SegmentDefinitionConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["ttl","id","runs"],"properties":{"ttl":{"type":"string"},"id":{"type":"string"},"runs":{"type":"array","items":{"type":"object","required":["out","ps","pl"],"properties":{"out":{"type":"string"},"ps":{"type":"integer","minimum":0},"pl":{"type":"integer","minimum":0}}}}}})json"};

static constexpr auto SegmentRenderStateConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["seg","en","rm","pal","pp","stg"],"properties":{"seg":{"type":"string"},"en":{"type":"boolean"},"rm":{"oneOf":[{"type":"integer","enum":[0,1,2]},{"type":"string","enum":["off","effect","external"]}]},"pal":{"type":"string"},"pp":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}},"stg":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json"};

static constexpr auto SegmentDefinitionReadModelSchema =
    StaticSchemaString{
        R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentDefinitionConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr auto SegmentRenderStateReadModelSchema =
    StaticSchemaString{
        R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentRenderStateConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr const char* OutputsDocumentKey = "outputs.msgpack";
static constexpr const char* SegmentDocumentKey = "segments.msgpack";
static constexpr const char* RenderStateDocumentKey = "render-state.msgpack";

namespace SegmentJsonKeys
{
static constexpr const char* OutputKey = "out";
static constexpr const char* PhysicalStart = "ps";
static constexpr const char* PhysicalLength = "pl";
static constexpr const char* Title = "ttl";
static constexpr const char* Key = "id";
static constexpr const char* Runs = "runs";
static constexpr const char* Segments = "segs";
} // namespace SegmentJsonKeys

namespace OutputJsonKeys
{
static constexpr const char* Key = "id";
static constexpr const char* Enabled = "en";
static constexpr const char* Type = "tp";
static constexpr const char* Length = "len";
static constexpr const char* Reversed = "rev";
static constexpr const char* InvertedOutput = "inv";
static constexpr const char* InvertGamma = "igm";
static constexpr const char* GammaMethod = "gam";
static constexpr const char* AutoWhiteLevel = "awl";
static constexpr const char* ColorOrder = "ord";
static constexpr const char* ProtocolColorModel = "pcm";
static constexpr const char* Timing = "tim";
static constexpr const char* IdleHigh = "idh";
static constexpr const char* Pin = "pin";
static constexpr const char* Pins = "pins";
static constexpr const char* PioUnit = "pio";
static constexpr const char* FrequencyKHz = "freq";
static constexpr const char* Driver = "drv";
static constexpr const char* ProviderId = "prov";
static constexpr const char* ChannelPins = "chan";
static constexpr const char* PixelBacked = "px";
static constexpr const char* T0hNs = "tah";
static constexpr const char* T0lNs = "tal";
static constexpr const char* T1hNs = "tbh";
static constexpr const char* T1lNs = "tbl";
static constexpr const char* ResetNs = "rst";
static constexpr const char* Cadence = "cad";
static constexpr const char* Outputs = "outs";
} // namespace OutputJsonKeys

namespace RenderStateJsonKeys
{
static constexpr const char* Id = "id";
static constexpr const char* Value = "val";
static constexpr const char* EffectId = "eid";
static constexpr const char* Enabled = "en";
static constexpr const char* Parameters = "prm";
static constexpr const char* SegmentKey = "seg";
static constexpr const char* RenderMode = "rm";
static constexpr const char* PaletteSource = "pal";
static constexpr const char* PaletteParameters = "pp";
static constexpr const char* EffectStages = "stg";
static constexpr const char* EffectParameters = "ep";
static constexpr const char* OverlayId = "oid";
static constexpr const char* OverlayParameters = "op";
static constexpr const char* Segments = "segs";
} // namespace RenderStateJsonKeys

[[nodiscard]] inline bool isDisplayColorComponent(const char value)
{
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(value))))
    {
        case 'r':
        case 'g':
        case 'b':
        case 'c':
        case 'w':
            return true;
        default:
            return false;
    }
}

[[nodiscard]] inline char displayColorStorageComponent(const char value)
{
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(value))))
    {
        case 'r':
            return 'R';
        case 'g':
            return 'G';
        case 'b':
            return 'B';
        case 'c':
            return 'C';
        case 'w':
            return 'W';
        default:
            return '\0';
    }
}

[[nodiscard]] inline int8_t decodeBase64Character(const char value)
{
    if (value >= 'A' && value <= 'Z')
    {
        return static_cast<int8_t>(value - 'A');
    }

    if (value >= 'a' && value <= 'z')
    {
        return static_cast<int8_t>(value - 'a' + 26);
    }

    if (value >= '0' && value <= '9')
    {
        return static_cast<int8_t>(value - '0' + 52);
    }

    if (value == '+')
    {
        return 62;
    }

    if (value == '/')
    {
        return 63;
    }

    return -1;
}

[[nodiscard]] inline bool decodeBase64(std::string_view encoded, std::vector<uint8_t>& bytes, std::string& error)
{
    bytes.clear();

    uint32_t accumulator = 0;
    uint8_t bitCount = 0;
    bool seenPadding = false;
    uint8_t paddingCount = 0;

    for (const char rawCharacter : encoded)
    {
        if (rawCharacter == '=')
        {
            seenPadding = true;
            ++paddingCount;
            if (paddingCount > 2)
            {
                error = "Field 'colors' contains invalid base64 padding";
                return false;
            }
            continue;
        }

        const int8_t decodedValue = decodeBase64Character(rawCharacter);
        if (decodedValue < 0)
        {
            error = "Field 'colors' contains invalid base64 characters";
            return false;
        }

        if (seenPadding)
        {
            error = "Field 'colors' contains non-padding characters after '='";
            return false;
        }

        accumulator = (accumulator << 6U) | static_cast<uint32_t>(decodedValue);
        bitCount = static_cast<uint8_t>(bitCount + 6U);

        while (bitCount >= 8U)
        {
            bitCount = static_cast<uint8_t>(bitCount - 8U);
            bytes.push_back(static_cast<uint8_t>((accumulator >> bitCount) & 0xFFU));
        }
    }

    if (bitCount > 0U)
    {
        const uint32_t remainderMask = (1U << bitCount) - 1U;
        if ((accumulator & remainderMask) != 0U)
        {
            error = "Field 'colors' contains invalid trailing base64 bits";
            return false;
        }
    }

    return true;
}

[[nodiscard]] inline uint16_t expandDisplayColorComponent8(const uint8_t value)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(value) << 8U) | value);
}

[[nodiscard]] inline bool parseDisplayColorEncoding(std::string_view encoded, std::string& componentOrder,
                                                    uint8_t& componentBitDepth, std::string_view& payload,
                                                    std::string& error)
{
    const size_t separatorIndex = encoded.find(':');
    if (separatorIndex == std::string_view::npos)
    {
        error = "Field 'colors' must use the format <component-order><bit-depth>:<base64>";
        return false;
    }

    const std::string_view encoding = encoded.substr(0, separatorIndex);
    payload = encoded.substr(separatorIndex + 1U);

    if (encoding.size() < 2U)
    {
        error = "Field 'colors' must declare a component order and bit depth";
        return false;
    }

    componentBitDepth = 0;
    std::string_view componentOrderView;
    if (encoding.ends_with("16"))
    {
        componentBitDepth = 16;
        componentOrderView = encoding.substr(0, encoding.size() - 2U);
    }
    else if (encoding.back() == '8')
    {
        componentBitDepth = 8;
        componentOrderView = encoding.substr(0, encoding.size() - 1U);
    }
    else
    {
        error = "Field 'colors' bit depth must be 8 or 16";
        return false;
    }

    if (componentOrderView.empty())
    {
        error = "Field 'colors' component order cannot be empty";
        return false;
    }

    std::array<bool, 5> seenComponents = {false, false, false, false, false};
    componentOrder.clear();
    componentOrder.reserve(componentOrderView.size());

    for (const char rawComponent : componentOrderView)
    {
        const char component = static_cast<char>(std::tolower(static_cast<unsigned char>(rawComponent)));
        if (!isDisplayColorComponent(component))
        {
            error = "Field 'colors' component order may only use r, g, b, c, and w";
            return false;
        }

        const size_t seenIndex = component == 'r'   ? 0U
                                 : component == 'g' ? 1U
                                 : component == 'b' ? 2U
                                 : component == 'c' ? 3U
                                                    : 4U;
        if (seenComponents[seenIndex])
        {
            error = "Field 'colors' component order cannot repeat components";
            return false;
        }

        seenComponents[seenIndex] = true;
        componentOrder.push_back(component);
    }

    return true;
}

[[nodiscard]] inline bool decodeDisplayColors(std::string_view encoded, std::vector<Color>& colors, std::string& error)
{
    std::string componentOrder;
    uint8_t componentBitDepth = 0;
    std::string_view payload;
    if (!parseDisplayColorEncoding(encoded, componentOrder, componentBitDepth, payload, error))
    {
        return false;
    }

    std::vector<uint8_t> bytes;
    if (!decodeBase64(payload, bytes, error))
    {
        return false;
    }

    const size_t bytesPerComponent = static_cast<size_t>(componentBitDepth / 8U);
    const size_t bytesPerColor = componentOrder.size() * bytesPerComponent;
    if (bytesPerColor == 0U)
    {
        error = "Field 'colors' component layout is invalid";
        return false;
    }

    if ((bytes.size() % bytesPerColor) != 0U)
    {
        error = "Field 'colors' payload length does not match the declared component layout";
        return false;
    }

    colors.clear();
    colors.reserve(bytes.size() / bytesPerColor);

    size_t byteIndex = 0;
    while (byteIndex < bytes.size())
    {
        Color color{};
        for (const char component : componentOrder)
        {
            const char storageComponent = displayColorStorageComponent(component);
            if (storageComponent == '\0')
            {
                error = "Field 'colors' component layout is invalid";
                return false;
            }

            uint16_t value = 0;
            if (componentBitDepth == 8)
            {
                value = expandDisplayColorComponent8(bytes[byteIndex]);
                ++byteIndex;
            }
            else
            {
                value = static_cast<uint16_t>((static_cast<uint16_t>(bytes[byteIndex]) << 8U) |
                                              static_cast<uint16_t>(bytes[byteIndex + 1U]));
                byteIndex += 2U;
            }

            color[storageComponent] = static_cast<Color::ComponentType>(value);
        }

        colors.push_back(color);
    }

    return true;
}

[[nodiscard]] inline RenderStateConfigParameterValue renderStateParameterValueFromJson(const JsonVariantConst& json)
{
    if (json.is<bool>())
    {
        return json.as<bool>();
    }

    if (json.is<const char*>())
    {
        return std::string(json | "");
    }

    if (json.is<int8_t>() || json.is<int16_t>() || json.is<int32_t>() || json.is<int64_t>() || json.is<uint8_t>() ||
        json.is<uint16_t>() || json.is<uint32_t>())
    {
        return static_cast<int32_t>(json | 0);
    }

    if (json.is<float>() || json.is<double>())
    {
        return static_cast<float>(json | 0.0f);
    }

    return static_cast<int32_t>(json | 0);
}

inline void writeRenderStateParameterValue(JsonObject& json, const char* key,
                                           const RenderStateConfigParameterValue& value)
{
    std::visit([&json, key](const auto& concreteValue) { json[key] = concreteValue; }, value);
}

[[nodiscard]] inline SegmentRunConfig parseSegmentRunConfig(const JsonObjectConst& json)
{
    SegmentRunConfig config;
    config.outputKey = json[SegmentJsonKeys::OutputKey] | "";
    config.physicalStart = json[SegmentJsonKeys::PhysicalStart] | 0U;
    config.physicalLength = json[SegmentJsonKeys::PhysicalLength] | 0U;
    return config;
}

inline void writeSegmentRunConfig(JsonObject& json, const SegmentRunConfig& config)
{
    json[SegmentJsonKeys::OutputKey] = config.outputKey.c_str();
    json[SegmentJsonKeys::PhysicalStart] = config.physicalStart;
    json[SegmentJsonKeys::PhysicalLength] = config.physicalLength;
}

[[nodiscard]] inline SegmentDefinitionConfig parseSegmentDefinitionConfig(const JsonObjectConst& json)
{
    SegmentDefinitionConfig config;
    config.title = json[SegmentJsonKeys::Title] | "";
    config.key = json[SegmentJsonKeys::Key] | "";

    JsonArrayConst runsJson = json[SegmentJsonKeys::Runs].as<JsonArrayConst>();
    config.runs.reserve(runsJson.size());
    for (JsonVariantConst runValue : runsJson)
    {
        config.runs.push_back(parseSegmentRunConfig(runValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeSegmentDefinitionConfig(JsonObject& json, const SegmentDefinitionConfig& config)
{
    json[SegmentJsonKeys::Title] = config.title.c_str();
    json[SegmentJsonKeys::Key] = config.key.c_str();

    JsonArray runsJson = json[SegmentJsonKeys::Runs].to<JsonArray>();
    for (const SegmentRunConfig& run : config.runs)
    {
        JsonObject runJson = runsJson.add<JsonObject>();
        writeSegmentRunConfig(runJson, run);
    }
}

[[nodiscard]] inline RenderEffectParameterConfig parseRenderEffectParameterConfig(const JsonObjectConst& json)
{
    RenderEffectParameterConfig config;
    config.id = json[RenderStateJsonKeys::Id] | "";
    config.value = renderStateParameterValueFromJson(json[RenderStateJsonKeys::Value].as<JsonVariantConst>());
    return config;
}

inline void writeRenderEffectParameterConfig(JsonObject& json, const RenderEffectParameterConfig& config)
{
    json[RenderStateJsonKeys::Id] = config.id.c_str();
    writeRenderStateParameterValue(json, RenderStateJsonKeys::Value, config.value);
}

[[nodiscard]] inline RenderEffectStageConfig parseRenderEffectStageConfig(const JsonObjectConst& json)
{
    RenderEffectStageConfig config;
    config.effectId = json[RenderStateJsonKeys::EffectId] | "";
    config.enabled = json[RenderStateJsonKeys::Enabled].isNull()
                         ? true
                         : static_cast<bool>(json[RenderStateJsonKeys::Enabled] | true);

    JsonArrayConst parametersJson = json[RenderStateJsonKeys::Parameters].as<JsonArrayConst>();
    config.parameters.reserve(parametersJson.size());
    for (JsonVariantConst parameterValue : parametersJson)
    {
        config.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    return config;
}

inline void writeRenderEffectStageConfig(JsonObject& json, const RenderEffectStageConfig& config)
{
    json[RenderStateJsonKeys::EffectId] = config.effectId.c_str();
    json[RenderStateJsonKeys::Enabled] = config.enabled;

    JsonArray parametersJson = json[RenderStateJsonKeys::Parameters].to<JsonArray>();
    for (const RenderEffectParameterConfig& parameter : config.parameters)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }
}

[[nodiscard]] inline SegmentRenderStateConfig parseSegmentRenderStateConfig(const JsonObjectConst& json)
{
    SegmentRenderStateConfig config;
    config.segmentKey = json[RenderStateJsonKeys::SegmentKey] | "";
    config.enabled = json[RenderStateJsonKeys::Enabled].isNull()
                         ? true
                         : static_cast<bool>(json[RenderStateJsonKeys::Enabled] | true);

    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    const JsonVariantConst renderModeJson = json[RenderStateJsonKeys::RenderMode].as<JsonVariantConst>();
    if (renderModeJson.is<uint8_t>() || renderModeJson.is<uint16_t>() || renderModeJson.is<uint32_t>() ||
        renderModeJson.is<int>())
    {
        const uint8_t storedValue = static_cast<uint8_t>(renderModeJson.as<uint32_t>());
        if (storedValue <= static_cast<uint8_t>(SegmentRenderMode::External))
        {
            renderMode = static_cast<SegmentRenderMode>(storedValue);
        }
    }
    else if (!tryParseSegmentRenderMode(renderModeJson | "", renderMode))
    {
        renderMode = SegmentRenderMode::Effect;
    }

    config.renderMode = renderMode;
    config.paletteSource = json[RenderStateJsonKeys::PaletteSource] | "";

    JsonArrayConst paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters].as<JsonArrayConst>();
    config.paletteParameters.reserve(paletteParametersJson.size());
    for (JsonVariantConst parameterValue : paletteParametersJson)
    {
        config.paletteParameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
    }

    if (json[RenderStateJsonKeys::EffectStages].is<JsonArrayConst>())
    {
        JsonArrayConst stagesJson = json[RenderStateJsonKeys::EffectStages].as<JsonArrayConst>();
        config.effectStages.reserve(stagesJson.size());
        for (JsonVariantConst stageValue : stagesJson)
        {
            config.effectStages.push_back(parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }
    }
    else
    {
        RenderEffectStageConfig baseStage;
        baseStage.effectId = json[RenderStateJsonKeys::EffectId] | "";

        JsonArrayConst parametersJson = json[RenderStateJsonKeys::EffectParameters].as<JsonArrayConst>();
        baseStage.parameters.reserve(parametersJson.size());
        for (JsonVariantConst parameterValue : parametersJson)
        {
            baseStage.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
        }

        if (!baseStage.effectId.empty() || !baseStage.parameters.empty())
        {
            config.effectStages.push_back(std::move(baseStage));
        }

        RenderEffectStageConfig overlayStage;
        overlayStage.effectId = json[RenderStateJsonKeys::OverlayId] | "";

        JsonArrayConst overlayParametersJson = json[RenderStateJsonKeys::OverlayParameters].as<JsonArrayConst>();
        overlayStage.parameters.reserve(overlayParametersJson.size());
        for (JsonVariantConst parameterValue : overlayParametersJson)
        {
            overlayStage.parameters.push_back(parseRenderEffectParameterConfig(parameterValue.as<JsonObjectConst>()));
        }

        if (!overlayStage.effectId.empty() || !overlayStage.parameters.empty())
        {
            config.effectStages.push_back(std::move(overlayStage));
        }
    }

    return config;
}

inline void writeSegmentRenderStateConfig(JsonObject& json, const SegmentRenderStateConfig& config)
{
    json[RenderStateJsonKeys::SegmentKey] = config.segmentKey.c_str();
    json[RenderStateJsonKeys::Enabled] = config.enabled;
    json[RenderStateJsonKeys::RenderMode] = static_cast<uint8_t>(config.renderMode);
    json[RenderStateJsonKeys::PaletteSource] = config.paletteSource.c_str();

    JsonArray paletteParametersJson = json[RenderStateJsonKeys::PaletteParameters].to<JsonArray>();
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        JsonObject parameterJson = paletteParametersJson.add<JsonObject>();
        writeRenderEffectParameterConfig(parameterJson, parameter);
    }

    JsonArray effectStagesJson = json[RenderStateJsonKeys::EffectStages].to<JsonArray>();
    for (const RenderEffectStageConfig& effectStage : config.effectStages)
    {
        JsonObject effectStageJson = effectStagesJson.add<JsonObject>();
        writeRenderEffectStageConfig(effectStageJson, effectStage);
    }
}

} // namespace PicoLED::MsgBus::Rendering::Detail