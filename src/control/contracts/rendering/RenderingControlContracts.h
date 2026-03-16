#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "control/contracts/ControlJsonCodecSupport.h"
#include "control/contracts/rendering/RenderingJsonCodecDetail.h"
#include "render/PaletteDefinitions.h"
#include "util/Json.h"

namespace PicoLED
{

namespace RenderingControl
{

namespace Schema
{

using ControlJsonCodecSupport::StaticSchemaString;

static constexpr auto OutputConfigSchema = StaticSchemaString{
    R"json({"oneOf":[{"type":"object","required":["id","en","tp","len","rev","inv","igm","gam","awl","ord","pcm","tim","idh","pio"],"properties":{"kd":{"type":"integer","enum":[0]},"id":{"type":"string"},"en":{"type":"boolean"},"tp":{"type":"string"},"len":{"type":"integer","minimum":0},"rev":{"type":"boolean"},"inv":{"type":"boolean"},"igm":{"type":"boolean"},"gam":{"type":"string"},"awl":{"type":"string"},"ord":{"type":"string"},"pcm":{"type":"string"},"tim":{"type":"object","required":["tah","tal","tbh","tbl","rst","cad"],"properties":{"tah":{"type":"integer","minimum":0},"tal":{"type":"integer","minimum":0},"tbh":{"type":"integer","minimum":0},"tbl":{"type":"integer","minimum":0},"rst":{"type":"integer","minimum":0},"cad":{"type":"integer","enum":[3,4]}}},"idh":{"type":"boolean"},"pin":{"type":"integer","minimum":0,"maximum":255},"pins":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"integer","minimum":0,"maximum":255}},"pio":{"type":"integer","minimum":0,"maximum":255},"freq":{"type":"integer","minimum":0}}},{"type":"object","required":["id","en","drv","chan","px"],"properties":{"kd":{"type":"integer","enum":[1]},"id":{"type":"string"},"en":{"type":"boolean"},"drv":{"type":"string"},"prov":{"type":"string"},"chan":{"type":"object","properties":{"r":{"type":"integer","minimum":0,"maximum":255},"g":{"type":"integer","minimum":0,"maximum":255},"b":{"type":"integer","minimum":0,"maximum":255},"w":{"type":"integer","minimum":0,"maximum":255},"c":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false},"px":{"type":"boolean"}}}]})json"};

static constexpr auto SegmentDefinitionConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["ttl","id","runs"],"properties":{"ttl":{"type":"string"},"id":{"type":"string"},"runs":{"type":"array","items":{"type":"object","required":["out","ps","pl"],"properties":{"out":{"type":"string"},"ps":{"type":"integer","minimum":0},"pl":{"type":"integer","minimum":0}}}}}})json"};

static constexpr auto SegmentRenderStateConfigSchema = StaticSchemaString{
    R"json({"type":"object","required":["seg","rm","pal","pp","stg"],"properties":{"seg":{"type":"string"},"rm":{"oneOf":[{"type":"integer","enum":[0,1,2]},{"type":"string","enum":["off","effect","external"]}]},"pal":{"type":"string"},"pp":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}},"stg":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json"};

static constexpr auto OutputReadModelSchema =
    StaticSchemaString{R"json({"type":"object","required":["schemaVersion","stateVersion","output"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"output":)json"} +
    OutputConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr auto SegmentDefinitionReadModelSchema =
    StaticSchemaString{R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentDefinitionConfigSchema + StaticSchemaString{R"json(}})json"};

static constexpr auto SegmentRenderStateReadModelSchema =
    StaticSchemaString{R"json({"type":"object","required":["schemaVersion","stateVersion","segment"],"properties":{"schemaVersion":{"type":"integer","minimum":1},"stateVersion":{"type":"integer","minimum":0},"segment":)json"} +
    SegmentRenderStateConfigSchema + StaticSchemaString{R"json(}})json"};

} // namespace Schema

struct GetOutputQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.output";

    std::string outputKey;
};

struct GetSegmentDefinitionQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.segment.definition";

    std::string segmentKey;
};

struct GetSegmentStateQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.segment.state";

    std::string segmentKey;
};

struct OutputReadModel
{
    static constexpr std::string_view JsonSchema = Schema::OutputReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    OutputConfig output;

    [[nodiscard]] static OutputReadModel fromJsonObject(const JsonObjectConst& json)
    {
        OutputReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.output = RenderingManagerSerialization::Detail::parseOutputConfig(json["output"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject outputJson = json["output"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeOutputConfig(outputJson, output);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct SegmentDefinitionReadModel
{
    static constexpr std::string_view JsonSchema = Schema::SegmentDefinitionReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentDefinitionConfig segment;

    [[nodiscard]] static SegmentDefinitionReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SegmentDefinitionReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.segment =
            RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject segmentJson = json["segment"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentDefinitionConfig(segmentJson, segment);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct SegmentRenderStateReadModel
{
    static constexpr std::string_view JsonSchema = Schema::SegmentRenderStateReadModelSchema;

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    SegmentRenderStateConfig segment;

    [[nodiscard]] static SegmentRenderStateReadModel fromJsonObject(const JsonObjectConst& json)
    {
        SegmentRenderStateReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1U;
        model.stateVersion = json["stateVersion"] | 0U;
        model.segment =
            RenderingManagerSerialization::Detail::parseSegmentRenderStateConfig(json["segment"].as<JsonObjectConst>());
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["stateVersion"] = stateVersion;
        JsonObject segmentJson = json["segment"].to<JsonObject>();
        RenderingManagerSerialization::Detail::writeSegmentRenderStateConfig(segmentJson, segment);
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct AddOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.add";

    OutputConfig output;
};

struct RemoveOutputCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.output.remove";

    std::string outputKey;
};

struct AddSegmentDefinitionCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.add";

    SegmentDefinitionConfig segment;
};

struct RemoveSegmentDefinitionCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.remove";

    std::string segmentKey;
};

struct UpsertSegmentStateCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.state.upsert";

    std::string segmentKey;
};

struct RemoveSegmentStateCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.state.remove";

    std::string segmentKey;
};

struct SetSegmentRenderModeCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.render-mode.set";

    std::string segmentKey;
    std::string renderMode = std::string(SegmentRenderModeEffect);
};

struct SetSegmentPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.palette.set";

    std::string segmentKey;
    std::string paletteSource;
    std::vector<RenderPaletteParameterConfig> paletteParameters;
};

struct SetSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.set";

    std::string segmentKey;
    uint32_t stageIndex = 0;
    RenderEffectStageConfig effectStage;
};

struct RemoveSegmentEffectStageCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stage.remove";

    std::string segmentKey;
    uint32_t stageIndex = 0;
};

struct SetSegmentEffectStagesCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect-stages.set";

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;
};

struct SetSegmentDisplayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.display.set";

    std::string segmentKey;
    std::vector<Color> colors;
};

} // namespace RenderingControl

} // namespace PicoLED

namespace PicoLED
{

namespace RenderingControl::Detail
{

[[nodiscard]] inline char toLowerAscii(const char value)
{
    if (value >= 'A' && value <= 'Z')
    {
        return static_cast<char>(value - 'A' + 'a');
    }

    return value;
}

[[nodiscard]] inline bool isDisplayColorComponent(const char value)
{
    switch (toLowerAscii(value))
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
    switch (toLowerAscii(value))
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
        const char component = toLowerAscii(rawComponent);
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

[[nodiscard]] inline uint16_t readColorComponent(const JsonObjectConst& json, const char* lowerKey,
                                                 const char* upperKey)
{
    return static_cast<uint16_t>(json[lowerKey] | json[upperKey] | 0);
}

[[nodiscard]] inline Color readColor(const JsonObjectConst& json)
{
    return Color{readColorComponent(json, "r", "R"), readColorComponent(json, "g", "G"),
                 readColorComponent(json, "b", "B"), readColorComponent(json, "c", "C"),
                 readColorComponent(json, "w", "W")};
}

} // namespace RenderingControl::Detail

template <> struct JsonContractTraits<RenderingControl::GetOutputQuery>
{
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::GetOutputQuery fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::GetOutputQuery query;
        query.outputKey = json["outputKey"] | "";
        return query;
    }
};

template <> struct JsonContractTraits<RenderingControl::GetSegmentDefinitionQuery>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::GetSegmentDefinitionQuery fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::GetSegmentDefinitionQuery query;
        query.segmentKey = json["segmentKey"] | "";
        return query;
    }
};

template <> struct JsonContractTraits<RenderingControl::GetSegmentStateQuery>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::GetSegmentStateQuery fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::GetSegmentStateQuery query;
        query.segmentKey = json["segmentKey"] | "";
        return query;
    }
};

template <> struct JsonContractTraits<RenderingControl::AddOutputCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["output"],"properties":{"output":{"oneOf":[{"type":"object","required":["id","en","tp","len","rev","inv","igm","gam","awl","ord","pcm","tim","idh","pio"],"properties":{"kd":{"type":"integer","enum":[0]},"id":{"type":"string"},"en":{"type":"boolean"},"tp":{"type":"string"},"len":{"type":"integer","minimum":0},"rev":{"type":"boolean"},"inv":{"type":"boolean"},"igm":{"type":"boolean"},"gam":{"type":"string"},"awl":{"type":"string"},"ord":{"type":"string"},"pcm":{"type":"string"},"tim":{"type":"object","required":["tah","tal","tbh","tbl","rst","cad"],"properties":{"tah":{"type":"integer","minimum":0},"tal":{"type":"integer","minimum":0},"tbh":{"type":"integer","minimum":0},"tbl":{"type":"integer","minimum":0},"rst":{"type":"integer","minimum":0},"cad":{"type":"integer","enum":[3,4]}}},"idh":{"type":"boolean"},"pin":{"type":"integer","minimum":0,"maximum":255},"pins":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"integer","minimum":0,"maximum":255}},"pio":{"type":"integer","minimum":0,"maximum":255},"freq":{"type":"integer","minimum":0}}},{"type":"object","required":["id","en","drv","chan","px"],"properties":{"kd":{"type":"integer","enum":[1]},"id":{"type":"string"},"en":{"type":"boolean"},"drv":{"type":"string"},"prov":{"type":"string"},"chan":{"type":"object","properties":{"r":{"type":"integer","minimum":0,"maximum":255},"g":{"type":"integer","minimum":0,"maximum":255},"b":{"type":"integer","minimum":0,"maximum":255},"w":{"type":"integer","minimum":0,"maximum":255},"c":{"type":"integer","minimum":0,"maximum":255}},"additionalProperties":false},"px":{"type":"boolean"}}}]}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireObjectField(json, "output", "Field 'output' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::AddOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AddOutputCommand command;
        command.output = RenderingManagerSerialization::Detail::parseOutputConfig(json["output"].as<JsonObjectConst>());
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveOutputCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["outputKey"],"properties":{"outputKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "outputKey", "Field 'outputKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveOutputCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveOutputCommand command;
        command.outputKey = json["outputKey"] | "";
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::AddSegmentDefinitionCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segment"],"properties":{"segment":{"type":"object","required":["ttl","id","runs"],"properties":{"ttl":{"type":"string"},"id":{"type":"string"},"runs":{"type":"array","items":{"type":"object","required":["out","ps","pl"],"properties":{"out":{"type":"string"},"ps":{"type":"integer","minimum":0},"pl":{"type":"integer","minimum":0}}}}}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireObjectField(json, "segment", "Field 'segment' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::AddSegmentDefinitionCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::AddSegmentDefinitionCommand command;
        command.segment =
            RenderingManagerSerialization::Detail::parseSegmentDefinitionConfig(json["segment"].as<JsonObjectConst>());
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentDefinitionCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentDefinitionCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentDefinitionCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::UpsertSegmentStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::UpsertSegmentStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::UpsertSegmentStateCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentStateCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey"],"properties":{"segmentKey":{"type":"string"}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        return ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentStateCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentStateCommand command;
        command.segmentKey = json["segmentKey"] | "";
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentRenderModeCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","renderMode"],"properties":{"segmentKey":{"type":"string"},"renderMode":{"type":"string","enum":["off","effect","external"]}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireStringField(json, "renderMode", "Field 'renderMode' must be a string");
        if (!result.ok)
        {
            return result;
        }

        SegmentRenderMode renderMode = SegmentRenderMode::Effect;
        if (!tryParseSegmentRenderMode(json["renderMode"] | "", renderMode))
        {
            return ControlJsonCodecSupport::invalidPayload(
                "Field 'renderMode' must be one of off, effect, or external");
        }

        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentRenderModeCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentRenderModeCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.renderMode = json["renderMode"] | std::string(SegmentRenderModeEffect).c_str();
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentPaletteCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","paletteSource"],"properties":{"segmentKey":{"type":"string"},"paletteSource":{"type":"string"},"paletteParameters":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result =
            ControlJsonCodecSupport::requireStringField(json, "paletteSource", "Field 'paletteSource' must be a string");
        if (!result.ok)
        {
            return result;
        }

        if (!json["paletteParameters"].isNull())
        {
            result = ControlJsonCodecSupport::requireArrayField(json, "paletteParameters",
                                                                "Field 'paletteParameters' must be an array");
            if (!result.ok)
            {
                return result;
            }
        }

        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentPaletteCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentPaletteCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.paletteSource = paletteSourceFromJsonValue(json["paletteSource"]);

        JsonArrayConst paletteParametersJson = json["paletteParameters"].as<JsonArrayConst>();
        command.paletteParameters.reserve(paletteParametersJson.size());
        for (JsonVariantConst parameterValue : paletteParametersJson)
        {
            command.paletteParameters.push_back(
                RenderingManagerSerialization::Detail::parseRenderEffectParameterConfig(
                    parameterValue.as<JsonObjectConst>()));
        }

        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectStageCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex","effectStage"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0},"effectStage":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireUint32Field(json, "stageIndex",
                                                             "Field 'stageIndex' must be a non-negative integer");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireObjectField(json, "effectStage",
                                                           "Field 'effectStage' must be a JSON object");
    }
    [[nodiscard]] static RenderingControl::SetSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        command.effectStage =
            RenderingManagerSerialization::Detail::parseRenderEffectStageConfig(json["effectStage"].as<JsonObjectConst>());
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::RemoveSegmentEffectStageCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","stageIndex"],"properties":{"segmentKey":{"type":"string"},"stageIndex":{"type":"integer","minimum":0}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireUint32Field(json, "stageIndex",
                                                           "Field 'stageIndex' must be a non-negative integer");
    }
    [[nodiscard]] static RenderingControl::RemoveSegmentEffectStageCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::RemoveSegmentEffectStageCommand command;
        command.segmentKey = json["segmentKey"] | "";
        command.stageIndex = json["stageIndex"] | 0U;
        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentEffectStagesCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","effectStages"],"properties":{"segmentKey":{"type":"string"},"effectStages":{"type":"array","items":{"type":"object","required":["eid","en","prm"],"properties":{"eid":{"type":"string"},"en":{"type":"boolean"},"prm":{"type":"array","items":{"type":"object","required":["id","val"],"properties":{"id":{"type":"string"},"val":{"oneOf":[{"type":"boolean"},{"type":"string"},{"type":"integer"},{"type":"number"}]}}}}}}}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        return ControlJsonCodecSupport::requireArrayField(json, "effectStages",
                                                          "Field 'effectStages' must be an array");
    }
    [[nodiscard]] static RenderingControl::SetSegmentEffectStagesCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentEffectStagesCommand command;
        command.segmentKey = json["segmentKey"] | "";

        JsonArrayConst effectStagesJson = json["effectStages"].as<JsonArrayConst>();
        command.effectStages.reserve(effectStagesJson.size());
        for (JsonVariantConst stageValue : effectStagesJson)
        {
            command.effectStages.push_back(
                RenderingManagerSerialization::Detail::parseRenderEffectStageConfig(stageValue.as<JsonObjectConst>()));
        }

        return command;
    }
};

template <> struct JsonContractTraits<RenderingControl::SetSegmentDisplayCommand>
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["segmentKey","colors"],"properties":{"segmentKey":{"type":"string"},"colors":{"type":"string","description":"Encoded display colors in the form <component-order><bit-depth>:<base64>, for example rgb8:..., gbr16:..., or rgbcw8:.... Component order may use r, g, b, c, and w once each. 16-bit component values are big-endian."}}})json";
    [[nodiscard]] static JsonValidationResult validateJsonObject(const JsonObjectConst& json)
    {
        JsonValidationResult result =
            ControlJsonCodecSupport::requireStringField(json, "segmentKey", "Field 'segmentKey' must be a string");
        if (!result.ok)
        {
            return result;
        }

        result = ControlJsonCodecSupport::requireStringField(json, "colors", "Field 'colors' must be a string");
        if (!result.ok)
        {
            return result;
        }

        std::vector<Color> colors;
        std::string error;
        if (!RenderingControl::Detail::decodeDisplayColors(json["colors"] | "", colors, error))
        {
            return ControlJsonCodecSupport::invalidPayload(std::move(error));
        }

        return JsonValidationResult::success();
    }
    [[nodiscard]] static RenderingControl::SetSegmentDisplayCommand fromJsonObject(const JsonObjectConst& json)
    {
        RenderingControl::SetSegmentDisplayCommand command;
        command.segmentKey = json["segmentKey"] | "";
        std::string error;
        (void)RenderingControl::Detail::decodeDisplayColors(json["colors"] | "", command.colors, error);
        return command;
    }
};

} // namespace PicoLED