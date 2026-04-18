#pragma once

#include <tuple>
#include <type_traits>

#include <LumaLinkJson.h>

#include "CatalogTypes.h"
#include "IdSpec.h"

namespace lumalink::effects
{

using PaletteKindSpec = lumalink::json::spec::enum_string<
    PaletteKind,
    lumalink::json::spec::enum_values<lumalink::json::spec::enum_value<PaletteKind::Generator, "generator",
                                                                       lumalink::json::schema_meta::title<"Generator">>,
                                      lumalink::json::spec::enum_value<PaletteKind::Stopped, "stopped",
                                                                       lumalink::json::schema_meta::title<"Stopped">>>>;

using EffectRegistrationSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::IdSpec>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

class EffectRegistrationCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, EffectRegistration>,
                      "EffectRegistrationCodec only supports EffectRegistration");

        return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
            lumalink::json::error_code::validation_failed, state.context,
            "effect registrations are runtime-only and cannot be deserialized"));
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, EffectRegistration>,
                      "EffectRegistrationCodec only supports EffectRegistration");

        if (value.id.empty())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context, "effect id is required"));
        }

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["id"] = value.id;
        object["displayName"] = value.displayName;
        object["sourceModule"] = value.sourceModule;
        object["description"] = value.description;
        object["tags"] = value.tags;

        const JsonDocument parameterSchemaDocument = value.getJsonSchema ? value.getJsonSchema() : JsonDocument{};
        const JsonVariantConst parameterSchema = parameterSchemaDocument.as<JsonVariantConst>();
        if (parameterSchema.isNull())
        {
            object["parameters"] = JsonObject();
        }
        else if (!parameterSchema.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "effect parameter schema must be an object"));
        }
        else
        {
            object["parameters"].set(parameterSchema);
        }

        return {};
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        auto result = lumalink::json::generate_schema<InnerSpec>(destination);
        if (!result.has_value())
        {
            return result;
        }

        JsonObject schema = destination.to<JsonObject>();
        JsonObject properties = schema["properties"].to<JsonObject>();
        JsonObject parameterSchema = properties["parameters"].to<JsonObject>();
        parameterSchema["type"] = "object";
        parameterSchema["description"] = "JSON Schema document describing the effect parameter object.";
        return {};
    }
};

using EffectRegistrationSpec = lumalink::json::spec::with_codec<EffectRegistrationSchemaSpec, EffectRegistrationCodec>;
using EffectCatalogSpec = lumalink::json::spec::array_of<EffectRegistrationSpec>;

using PaletteIdSpec = IdSpec;

namespace detail
{

inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos ||
           (source.find('#') == 0U && (source.length() == 7U || source.length() == 9U || source.length() == 11U ||
                                       source.length() == 13U || source.length() == 17U || source.length() == 21U));
}

} // namespace detail

using PaletteDisplayNameSpec =
    lumalink::json::spec::string<lumalink::json::opts::not_empty<"palette displayName is required">>;

using PaletteStopsSpec =
    lumalink::json::spec::string<lumalink::json::opts::not_empty<"palette stops are required">,
                                 lumalink::json::opts::pattern<detail::paletteSourceLooksLikeStops, "^(?=.*[,|]).+$",
                                                               "palette stops must use the stop-string format">>;

using PaletteRegistrationSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"kind", PaletteKindSpec>,
                                 lumalink::json::spec::field<"id", PaletteIdSpec>,
                                 lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

using StoppedPaletteRegistrationSchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"kind", PaletteKindSpec>,
                                 lumalink::json::spec::field<"id", PaletteIdSpec>,
                                 lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

namespace detail
{
struct PaletteRegistrationBinding
{
    using model_type = PaletteRegistration;

    static constexpr auto members =
        std::make_tuple(&PaletteRegistration::kind, &PaletteRegistration::id, &PaletteRegistration::displayName,
                        &PaletteRegistration::stops, &PaletteRegistration::parameters);
};

class StoppedPaletteRegistrationCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst source, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteRegistration>,
                      "StoppedPaletteRegistrationCodec only supports PaletteRegistration");

        auto decoded = lumalink::json::decoder<InnerSpec, T>::decode(source, state);
        if (!decoded.has_value())
        {
            return decoded;
        }

        if (decoded->kind != PaletteKind::Stopped)
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "stopped palette entries must use kind 'stopped'"));
        }

        if (!decoded->stops.has_value())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "stopped palette entries must include stops"));
        }

        return decoded;
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteRegistration>,
                      "StoppedPaletteRegistrationCodec only supports PaletteRegistration");

        if (value.kind != PaletteKind::Stopped)
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "stopped palette entries must use kind 'stopped'"));
        }

        if (!value.stops.has_value())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "stopped palette entries must include stops"));
        }

        return lumalink::json::encoder<InnerSpec, T>::encode(value, destination, state);
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        return lumalink::json::generate_schema<typename InnerSpec::inner_spec>(destination);
    }
};

} // namespace detail

using PaletteRegistrationBoundObjectSpec =
    lumalink::json::spec::with_object_binding<PaletteRegistrationSchemaSpec, detail::PaletteRegistrationBinding>;

using PaletteRegistrationSpec = PaletteRegistrationBoundObjectSpec;

using PaletteRegistrationOpenApiSpec = PaletteRegistrationSchemaSpec;
using StoppedPaletteRegistrationOpenApiSpec = StoppedPaletteRegistrationSchemaSpec;

using StoppedPaletteRegistrationSpec = lumalink::json::spec::with_codec<
    lumalink::json::spec::with_object_binding<StoppedPaletteRegistrationSchemaSpec, detail::PaletteRegistrationBinding>,
    detail::StoppedPaletteRegistrationCodec>;

using PaletteCatalogSpec = lumalink::json::spec::array_of<PaletteRegistrationSpec>;
using PaletteCatalogOpenApiSpec = lumalink::json::spec::array_of<PaletteRegistrationOpenApiSpec>;

using PaletteIdListSpec = lumalink::json::spec::array_of<PaletteIdSpec>;

using HomepagePaletteCurationDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"paletteIds", PaletteIdListSpec>>;
using HomepagePaletteCurationSpec = PaletteIdListSpec;

} // namespace lumalink::effects
