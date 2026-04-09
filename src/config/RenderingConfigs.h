#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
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

struct OutputDefinition
{
    JsonDocument document{};

    OutputDefinition() = default;

    explicit OutputDefinition(JsonDocument documentValue) : document(std::move(documentValue)) {}

    explicit OutputDefinition(const JsonObjectConst json) { document.set(json); }

    OutputDefinition(const OutputDefinition& other) { document.set(other.document.as<JsonVariantConst>()); }

    OutputDefinition& operator=(const OutputDefinition& other)
    {
        if (this != &other)
        {
            document.clear();
            document.set(other.document.as<JsonVariantConst>());
        }

        return *this;
    }

    OutputDefinition(OutputDefinition&&) noexcept = default;
    OutputDefinition& operator=(OutputDefinition&&) noexcept = default;
};

struct OutputsConfig
{
    std::vector<OutputDefinition> outputs;
};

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