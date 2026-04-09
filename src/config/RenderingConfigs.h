#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "core/IPixelBus.h"
#include "render/BaseEffect.h"
#include "render/RenderStateTypes.h"
#include "render/RenderStateTypesJsonSpecs.h"
#include "kernel/EffectRegistration.h"
#include "util/DispatchError.h"
#include "util/Json.h"

namespace lumalink
{

namespace output_json
{

struct OutputTimingDocument
{
    std::optional<uint32_t> t0hNs = std::nullopt;
    std::optional<uint32_t> t0lNs = std::nullopt;
    std::optional<uint32_t> t1hNs = std::nullopt;
    std::optional<uint32_t> t1lNs = std::nullopt;
    std::optional<uint32_t> resetNs = std::nullopt;
    std::optional<uint8_t> cadence = std::nullopt;
};

struct OutputChannelPinsDocument
{
    std::optional<int32_t> r = std::nullopt;
    std::optional<int32_t> g = std::nullopt;
    std::optional<int32_t> b = std::nullopt;
    std::optional<int32_t> w = std::nullopt;
    std::optional<int32_t> c = std::nullopt;
};

struct StripOutputDefinitionDocument
{
    std::string key;
    std::optional<std::string> title = std::nullopt;
    std::optional<bool> enabled = std::nullopt;
    std::string type;
    std::optional<uint32_t> length = std::nullopt;
    std::optional<bool> reversed = std::nullopt;
    std::optional<bool> invertedOutput = std::nullopt;
    std::optional<bool> invertGamma = std::nullopt;
    std::optional<std::string> gammaMethod = std::nullopt;
    std::optional<bool> autoWhiteLevel = std::nullopt;
    std::optional<std::string> colorOrder = std::nullopt;
    std::optional<std::string> protocolColorModel = std::nullopt;
    std::optional<OutputTimingDocument> timing = std::nullopt;
    std::optional<bool> idleHigh = std::nullopt;
    std::optional<uint8_t> pin = std::nullopt;
    std::vector<uint8_t> pins{};
    std::optional<uint8_t> pioUnit = std::nullopt;
    std::optional<uint32_t> frequencyKHz = std::nullopt;
    std::optional<std::string> providerId = std::nullopt;
    std::optional<bool> pixelBacked = std::nullopt;
};

struct PwmLightOutputDefinitionDocument
{
    std::string key;
    std::optional<std::string> title = std::nullopt;
    std::optional<bool> enabled = std::nullopt;
    std::string driver;
    std::optional<OutputChannelPinsDocument> channelPins = std::nullopt;
    std::optional<std::string> providerId = std::nullopt;
    std::optional<bool> pixelBacked = std::nullopt;
};

struct UnknownOutputDefinitionDocument
{
    JsonDocument document{};

    UnknownOutputDefinitionDocument() = default;
    explicit UnknownOutputDefinitionDocument(JsonDocument documentValue) : document(std::move(documentValue)) {}
    explicit UnknownOutputDefinitionDocument(const JsonObjectConst json) { document.set(json); }

    UnknownOutputDefinitionDocument(const UnknownOutputDefinitionDocument& other)
    {
        document.set(other.document.as<JsonVariantConst>());
    }

    UnknownOutputDefinitionDocument& operator=(const UnknownOutputDefinitionDocument& other)
    {
        if (this != &other)
        {
            document.clear();
            document.set(other.document.as<JsonVariantConst>());
        }

        return *this;
    }

    UnknownOutputDefinitionDocument(UnknownOutputDefinitionDocument&&) noexcept = default;
    UnknownOutputDefinitionDocument& operator=(UnknownOutputDefinitionDocument&&) noexcept = default;
};

using OutputDefinitionVariant =
    std::variant<UnknownOutputDefinitionDocument, StripOutputDefinitionDocument, PwmLightOutputDefinitionDocument>;

} // namespace output_json

struct OutputDefinition
{
    output_json::OutputDefinitionVariant value{};

    OutputDefinition() = default;
    explicit OutputDefinition(output_json::UnknownOutputDefinitionDocument documentValue)
        : value(std::move(documentValue))
    {
    }
    explicit OutputDefinition(output_json::StripOutputDefinitionDocument documentValue)
        : value(std::move(documentValue))
    {
    }
    explicit OutputDefinition(output_json::PwmLightOutputDefinitionDocument documentValue)
        : value(std::move(documentValue))
    {
    }

    explicit OutputDefinition(JsonDocument documentValue);
    explicit OutputDefinition(const JsonObjectConst json);

    OutputDefinition(const OutputDefinition&) = default;
    OutputDefinition& operator=(const OutputDefinition&) = default;
    OutputDefinition(OutputDefinition&&) noexcept = default;
    OutputDefinition& operator=(OutputDefinition&&) noexcept = default;
};

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;

    [[nodiscard]] bool operator==(const OutputsConfig& other) const = default;
};

using OutputsConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outs", lumalink::json::spec::array_of<OutputDefinitionSpec>>>;

namespace output_json
{

namespace keys
{
static constexpr const char* Key = "id";
static constexpr const char* Title = "ttl";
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
} // namespace keys

using OutputTimingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tah", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tal", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbh", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbl", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"rst", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cad", lumalink::json::spec::integer<>>>;

using OutputChannelPinsSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"r", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"g", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"b", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"w", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"c", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using OutputDefinitionSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ttl", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"tp", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"drv", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"len", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"rev", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"inv", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"igm", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"gam", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"awl", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"ord", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"pcm", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"tim", lumalink::json::spec::optional<OutputTimingSpec>>,
    lumalink::json::spec::field<"idh", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"pin", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<
        "pins", lumalink::json::spec::optional<lumalink::json::spec::array_of<lumalink::json::spec::integer<>>>>,
    lumalink::json::spec::field<"pio", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"freq", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"prov", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"chan", lumalink::json::spec::optional<OutputChannelPinsSpec>>,
    lumalink::json::spec::field<"px", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>>;

namespace detail
{

[[nodiscard]] inline std::optional<std::string> optionalString(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return std::string(value | "");
}

[[nodiscard]] inline std::optional<bool> optionalBool(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return value | false;
}

template <typename T>
[[nodiscard]] inline std::optional<T> optionalUnsigned(const JsonObjectConst source, const char* key)
{
    const JsonVariantConst value = source[key];
    if (value.isUnbound() || value.isNull())
    {
        return std::nullopt;
    }

    return static_cast<T>(value | 0U);
}

template <typename T>
inline void writeOptional(JsonObject destination, const char* key, const std::optional<T>& value)
{
    if (value.has_value())
    {
        destination[key] = *value;
    }
}

[[nodiscard]] inline std::optional<OutputTimingDocument> decodeTiming(const JsonObjectConst source)
{
    const JsonObjectConst timing = source[keys::Timing].as<JsonObjectConst>();
    if (timing.isNull())
    {
        return std::nullopt;
    }

    OutputTimingDocument document;
    document.t0hNs = optionalUnsigned<uint32_t>(timing, keys::T0hNs);
    document.t0lNs = optionalUnsigned<uint32_t>(timing, keys::T0lNs);
    document.t1hNs = optionalUnsigned<uint32_t>(timing, keys::T1hNs);
    document.t1lNs = optionalUnsigned<uint32_t>(timing, keys::T1lNs);
    document.resetNs = optionalUnsigned<uint32_t>(timing, keys::ResetNs);
    document.cadence = optionalUnsigned<uint8_t>(timing, keys::Cadence);
    return document;
}

[[nodiscard]] inline std::optional<OutputChannelPinsDocument> decodeChannelPins(const JsonObjectConst source)
{
    const JsonObjectConst channelPins = source[keys::ChannelPins].as<JsonObjectConst>();
    if (channelPins.isNull())
    {
        return std::nullopt;
    }

    OutputChannelPinsDocument document;
    const auto readChannel = [&channelPins](const char* key) -> std::optional<int32_t>
    {
        const JsonVariantConst value = channelPins[key];
        if (value.isUnbound() || value.isNull())
        {
            return std::nullopt;
        }

        return static_cast<int32_t>(value | 0);
    };

    document.r = readChannel("r");
    document.g = readChannel("g");
    document.b = readChannel("b");
    document.w = readChannel("w");
    document.c = readChannel("c");
    return document;
}

inline void encodeTiming(const OutputTimingDocument& timing, JsonObject destination)
{
    writeOptional(destination, keys::T0hNs, timing.t0hNs);
    writeOptional(destination, keys::T0lNs, timing.t0lNs);
    writeOptional(destination, keys::T1hNs, timing.t1hNs);
    writeOptional(destination, keys::T1lNs, timing.t1lNs);
    writeOptional(destination, keys::ResetNs, timing.resetNs);
    writeOptional(destination, keys::Cadence, timing.cadence);
}

inline void encodeChannelPins(const OutputChannelPinsDocument& channelPins, JsonObject destination)
{
    writeOptional(destination, "r", channelPins.r);
    writeOptional(destination, "g", channelPins.g);
    writeOptional(destination, "b", channelPins.b);
    writeOptional(destination, "w", channelPins.w);
    writeOptional(destination, "c", channelPins.c);
}

} // namespace detail

} // namespace output_json

using OutputDefinitionSpec = output_json::OutputDefinitionSpec;

[[nodiscard]] inline std::string_view outputKey(const JsonObjectConst outputConfig)
{
    return outputConfig[output_json::keys::Key] | "";
}

[[nodiscard]] inline std::string_view outputTitle(const JsonObjectConst outputConfig)
{
    return outputConfig[output_json::keys::Title] | "";
}

[[nodiscard]] inline std::string_view outputKey(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->key;
    }

    if (const auto* pwm = std::get_if<output_json::PwmLightOutputDefinitionDocument>(&output.value))
    {
        return pwm->key;
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr ? std::string_view{} : outputKey(unknown->document.as<JsonObjectConst>());
}

[[nodiscard]] inline std::string_view outputTitle(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->title.has_value() ? std::string_view(*strip->title) : std::string_view{};
    }

    if (const auto* pwm = std::get_if<output_json::PwmLightOutputDefinitionDocument>(&output.value))
    {
        return pwm->title.has_value() ? std::string_view(*pwm->title) : std::string_view{};
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr ? std::string_view{} : outputTitle(unknown->document.as<JsonObjectConst>());
}

[[nodiscard]] inline uint32_t outputLength(const OutputDefinition& output)
{
    if (const auto* strip = std::get_if<output_json::StripOutputDefinitionDocument>(&output.value))
    {
        return strip->length.value_or(0U);
    }

    if (std::holds_alternative<output_json::PwmLightOutputDefinitionDocument>(output.value))
    {
        return 0U;
    }

    const auto* unknown = std::get_if<output_json::UnknownOutputDefinitionDocument>(&output.value);
    return unknown == nullptr
               ? 0U
               : unknown->document.as<JsonObjectConst>()[output_json::keys::Length] | 0U;
}

inline OutputDefinition::OutputDefinition(JsonDocument documentValue)
{
    const auto decoded = lumalink::json::deserialize<OutputDefinition, OutputDefinitionSpec>(documentValue);
    if (decoded.has_value())
    {
        *this = *decoded;
        return;
    }

    value = output_json::UnknownOutputDefinitionDocument(std::move(documentValue));
}

inline OutputDefinition::OutputDefinition(const JsonObjectConst json)
{
    JsonDocument document;
    document.set(json);

    const auto decoded = lumalink::json::deserialize<OutputDefinition, OutputDefinitionSpec>(document);
    if (decoded.has_value())
    {
        *this = *decoded;
        return;
    }

    value = output_json::UnknownOutputDefinitionDocument(json);
}

enum class OutputTypePropertyKind : uint8_t
{
    Boolean,
    Integer,
    String,
    Object,
    Array,
};

template <> struct json::traits::enum_strings<OutputTypePropertyKind>
{
    static constexpr std::array<json::traits::enum_mapping_entry<OutputTypePropertyKind>, 5> values{{
        {"boolean", OutputTypePropertyKind::Boolean},
        {"integer", OutputTypePropertyKind::Integer},
        {"string", OutputTypePropertyKind::String},
        {"object", OutputTypePropertyKind::Object},
        {"array", OutputTypePropertyKind::Array},
    }};
};

struct OutputTypePropertyMetadata
{
    std::string key;
    OutputTypePropertyKind kind = OutputTypePropertyKind::String;
    bool required = false;
    std::optional<std::string> title = std::nullopt;
    std::optional<std::string> description = std::nullopt;
    std::optional<int64_t> minimum = std::nullopt;
    std::optional<int64_t> maximum = std::nullopt;
    std::vector<std::string> enumValues{};
    std::optional<std::string> constValue = std::nullopt;
    std::optional<std::string> schemaOverride = std::nullopt;

    [[nodiscard]] bool operator==(const OutputTypePropertyMetadata& other) const = default;
};

struct OutputTypeMetadata
{
    std::string type;
    std::string description;
    std::vector<OutputTypePropertyMetadata> properties{};
    std::vector<std::string> resourceHints{};

    [[nodiscard]] bool operator==(const OutputTypeMetadata& other) const = default;
};

struct OutputCapability
{
    std::string type;
    std::string description;
    JsonVariantConst configSchema{};
    std::vector<std::string> resourceHints{};
};

using OutputTypePropertyKindSpec = lumalink::json::spec::enum_string<OutputTypePropertyKind>;

using OutputTypePropertyMetadataSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"kind", OutputTypePropertyKindSpec>,
    lumalink::json::spec::field<"required", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"title", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"minimum", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"maximum", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"enumValues", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"constValue", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"schemaOverride", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;

using OutputTypeMetadataSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"properties", lumalink::json::spec::array_of<OutputTypePropertyMetadataSpec>>,
    lumalink::json::spec::field<"resourceHints", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using OutputCapabilitySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"type", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"configSchema", lumalink::json::spec::any<>>,
    lumalink::json::spec::field<"resourceHints", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using OutputCapabilitiesSpec = lumalink::json::spec::array_of<OutputCapabilitySpec>;

using SegmentRunConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"out", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"ps", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"pl", lumalink::json::spec::integer<>>>;

using SegmentDefinitionConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"ttl", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"cur", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

struct SegmentRunConfig
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;

    [[nodiscard]] bool operator==(const SegmentRunConfig& other) const = default;
};

struct SegmentDefinitionConfig
{
    std::string title;
    std::string key;
    bool curated = false;
    std::vector<SegmentRunConfig> runs;

    [[nodiscard]] bool operator==(const SegmentDefinitionConfig& other) const = default;
};

struct SegmentConfig
{
    std::vector<SegmentDefinitionConfig> segments;

    [[nodiscard]] bool operator==(const SegmentConfig& other) const = default;
};

using RenderStateConfigParameterValue = render::EffectParameterValue;

struct RenderEffectParameterConfig
{
    std::string id;
    RenderStateConfigParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterConfig& other) const = default;
};

using RenderPaletteParameterConfig = RenderEffectParameterConfig;

using RenderEffectParameterConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"val", render::EffectParameterValueSpec>>;

struct RenderEffectStageConfig
{
    std::string effectId;
    std::vector<RenderEffectParameterConfig> parameters;
    bool enabled = true;

    [[nodiscard]] bool operator==(const RenderEffectStageConfig& other) const = default;
};

using RenderEffectStageConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"eid", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"prm", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>>;

struct SegmentRenderStateConfig
{
    std::string segmentKey;
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    std::vector<RenderPaletteParameterConfig> paletteParameters;
    std::vector<RenderEffectStageConfig> effectStages;

    [[nodiscard]] bool operator==(const SegmentRenderStateConfig& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource && paletteParameters == other.paletteParameters &&
               effectStages == other.effectStages;
    }
};

using SegmentRenderStateConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"seg", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"rm", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"pal", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pp", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"stg", lumalink::json::spec::array_of<RenderEffectStageConfigSpec>>>;

struct RenderStateConfig
{
    std::vector<SegmentRenderStateConfig> segments;

    [[nodiscard]] bool operator==(const RenderStateConfig& other) const { return segments == other.segments; }
};

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentRenderStateConfigSpec>>>;

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

class OutputTypeDescriptor
{
  protected:
    OutputTypeMetadata metadata_;

    explicit OutputTypeDescriptor(OutputTypeMetadata metadata) : metadata_(metadata) {}

  public:
    virtual ~OutputTypeDescriptor() = default;

    [[nodiscard]] virtual std::string_view type() const { return metadata_.type; }
    [[nodiscard]] virtual std::string_view description() const { return metadata_.description; }
    [[nodiscard]] virtual const OutputTypeMetadata& metadata() const { return metadata_; }

    [[nodiscard]] virtual bool matches(JsonObjectConst config) const = 0;

    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const = 0;

    [[nodiscard]] virtual std::optional<MessageDispatchError> validate(JsonObjectConst config) const = 0;
};

} // namespace lumalink

namespace lumalink::json
{

template <> struct traits::object_fields<lumalink::OutputsConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::OutputsConfig::outputs);
};

template <> struct traits::object_fields<lumalink::SegmentConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::SegmentConfig::segments);
};

template <> struct traits::object_fields<lumalink::RenderStateConfig>
{
    static constexpr auto members = std::make_tuple(&lumalink::RenderStateConfig::segments);
};

template <>
struct decoder<lumalink::OutputDefinitionSpec, lumalink::OutputDefinition>
{
    static expected<lumalink::OutputDefinition> decode(const JsonVariantConst source, const decode_state& state)
    {
        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<lumalink::OutputDefinitionSpec>(
                error_code::unexpected_type,
                state.context,
                "expected object"));
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();
        const std::string key = object[lumalink::output_json::keys::Key] | "";
        const std::optional<std::string> title =
            lumalink::output_json::detail::optionalString(object, lumalink::output_json::keys::Title);
        const std::optional<bool> enabled =
            lumalink::output_json::detail::optionalBool(object, lumalink::output_json::keys::Enabled);

        const std::string driver = object[lumalink::output_json::keys::Driver] | "";
        if (!driver.empty())
        {
            lumalink::output_json::PwmLightOutputDefinitionDocument document;
            document.key = key;
            document.title = title;
            document.enabled = enabled;
            document.driver = driver;
            document.channelPins = lumalink::output_json::detail::decodeChannelPins(object);
            document.providerId = lumalink::output_json::detail::optionalString(
                object, lumalink::output_json::keys::ProviderId);
            document.pixelBacked = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::PixelBacked);
            return lumalink::OutputDefinition(std::move(document));
        }

        const std::string type = object[lumalink::output_json::keys::Type] | "";
        if (!type.empty())
        {
            lumalink::output_json::StripOutputDefinitionDocument document;
            document.key = key;
            document.title = title;
            document.enabled = enabled;
            document.type = type;
            document.length = lumalink::output_json::detail::optionalUnsigned<uint32_t>(
                object, lumalink::output_json::keys::Length);
            document.reversed = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::Reversed);
            document.invertedOutput = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::InvertedOutput);
            document.invertGamma = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::InvertGamma);
            document.gammaMethod = lumalink::output_json::detail::optionalString(
                object, lumalink::output_json::keys::GammaMethod);
            document.autoWhiteLevel = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::AutoWhiteLevel);
            document.colorOrder = lumalink::output_json::detail::optionalString(
                object, lumalink::output_json::keys::ColorOrder);
            document.protocolColorModel = lumalink::output_json::detail::optionalString(
                object, lumalink::output_json::keys::ProtocolColorModel);
            document.timing = lumalink::output_json::detail::decodeTiming(object);
            document.idleHigh = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::IdleHigh);
            document.pin = lumalink::output_json::detail::optionalUnsigned<uint8_t>(
                object, lumalink::output_json::keys::Pin);

            const JsonArrayConst pins = object[lumalink::output_json::keys::Pins].as<JsonArrayConst>();
            if (!pins.isNull())
            {
                document.pins.reserve(pins.size());
                for (JsonVariantConst pin : pins)
                {
                    document.pins.push_back(static_cast<uint8_t>(pin | 0U));
                }
            }

            document.pioUnit = lumalink::output_json::detail::optionalUnsigned<uint8_t>(
                object, lumalink::output_json::keys::PioUnit);
            document.frequencyKHz = lumalink::output_json::detail::optionalUnsigned<uint32_t>(
                object, lumalink::output_json::keys::FrequencyKHz);
            document.providerId = lumalink::output_json::detail::optionalString(
                object, lumalink::output_json::keys::ProviderId);
            document.pixelBacked = lumalink::output_json::detail::optionalBool(
                object, lumalink::output_json::keys::PixelBacked);
            return lumalink::OutputDefinition(std::move(document));
        }

        JsonDocument document;
        document.set(object);
        return lumalink::OutputDefinition(lumalink::output_json::UnknownOutputDefinitionDocument(std::move(document)));
    }
};

template <>
struct encoder<lumalink::OutputDefinitionSpec, lumalink::OutputDefinition>
{
    static expected_void encode(const lumalink::OutputDefinition& value, JsonVariant destination,
                                const encode_state& /*state*/)
    {
        JsonObject object = destination.to<JsonObject>();
        if (const auto* unknown = std::get_if<lumalink::output_json::UnknownOutputDefinitionDocument>(&value.value))
        {
            object.set(unknown->document.as<JsonVariantConst>());
            return {};
        }

        if (const auto* strip = std::get_if<lumalink::output_json::StripOutputDefinitionDocument>(&value.value))
        {
            object[lumalink::output_json::keys::Key] = strip->key;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Title, strip->title);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Enabled, strip->enabled);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::ProviderId, strip->providerId);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::PixelBacked, strip->pixelBacked);
            object[lumalink::output_json::keys::Type] = strip->type;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Length, strip->length);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Reversed, strip->reversed);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::InvertedOutput, strip->invertedOutput);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::InvertGamma, strip->invertGamma);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::GammaMethod, strip->gammaMethod);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::AutoWhiteLevel, strip->autoWhiteLevel);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::ColorOrder, strip->colorOrder);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::ProtocolColorModel,
                strip->protocolColorModel);
            if (strip->timing.has_value())
            {
                JsonObject timing = object[lumalink::output_json::keys::Timing].to<JsonObject>();
                lumalink::output_json::detail::encodeTiming(*strip->timing, timing);
            }
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::IdleHigh, strip->idleHigh);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Pin, strip->pin);
            if (!strip->pins.empty())
            {
                JsonArray pins = object[lumalink::output_json::keys::Pins].to<JsonArray>();
                for (const uint8_t pin : strip->pins)
                {
                    pins.add(pin);
                }
            }
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::PioUnit, strip->pioUnit);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::FrequencyKHz, strip->frequencyKHz);
            return {};
        }

        const auto* pwm = std::get_if<lumalink::output_json::PwmLightOutputDefinitionDocument>(&value.value);
        if (pwm != nullptr)
        {
            object[lumalink::output_json::keys::Key] = pwm->key;
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Title, pwm->title);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::Enabled, pwm->enabled);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::ProviderId, pwm->providerId);
            lumalink::output_json::detail::writeOptional(
                object, lumalink::output_json::keys::PixelBacked, pwm->pixelBacked);
            object[lumalink::output_json::keys::Driver] = pwm->driver;
            if (pwm->channelPins.has_value())
            {
                JsonObject channelPins = object[lumalink::output_json::keys::ChannelPins].to<JsonObject>();
                lumalink::output_json::detail::encodeChannelPins(*pwm->channelPins, channelPins);
            }
        }

        return {};
    }
};

} // namespace lumalink::json