#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "module/OutputTypeDescriptor.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::OutputTypePropertyKind>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::OutputTypePropertyKind>, 5> values{
        {
            {"boolean", lumalink::OutputTypePropertyKind::Boolean},
            {"integer", lumalink::OutputTypePropertyKind::Integer},
            {"string", lumalink::OutputTypePropertyKind::String},
            {"object", lumalink::OutputTypePropertyKind::Object},
            {"array", lumalink::OutputTypePropertyKind::Array},
        }};
};

namespace lumalink
{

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

} // namespace lumalink
