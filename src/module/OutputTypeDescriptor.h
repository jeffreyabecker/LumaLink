#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkJson.h>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "core/IPixelBus.h"
#include "util/Json.h"
#include "util/DispatchError.h"

namespace lumalink
{

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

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
    static constexpr std::array<json::traits::enum_mapping_entry<OutputTypePropertyKind>, 5> values{
        {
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
