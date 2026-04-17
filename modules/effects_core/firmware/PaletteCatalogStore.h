#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "ConfigurationManager.h"
#include "ICreatePalettes.h"
#include "IdSpec.h"
#include "EffectRegistration.h"
#include "render/JsonObjectDocument.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

enum class PaletteKind : uint8_t
{
    Generator,
    Stopped,
};

using PaletteKindSpec = lumalink::json::spec::enum_string<
    PaletteKind,
    lumalink::json::spec::enum_values<lumalink::json::spec::enum_value<PaletteKind::Generator, "generator",
                                                                       lumalink::json::schema_meta::title<"Generator">>,
                                      lumalink::json::spec::enum_value<PaletteKind::Stopped, "stopped",
                                                                       lumalink::json::schema_meta::title<"Stopped">>>>;

struct HomepagePaletteCurationDocument
{
    uint32_t schemaVersion = 1;
    std::string kind = "palette-homepage-curation";
    std::vector<std::string> paletteIds;

    bool operator==(const HomepagePaletteCurationDocument& other) const = default;
};
struct PaletteCatalogEntry
{
    PaletteKind kind = PaletteKind::Stopped;
    std::string id;
    std::string displayName;
    std::optional<std::string> stops = std::nullopt;
    JsonDocument parameters = render::makeEmptyEffectParameterSchema();

    bool operator==(const PaletteCatalogEntry& other) const
    {
        return kind == other.kind && id == other.id && displayName == other.displayName && stops == other.stops &&
               render::jsonDocumentEquals(parameters, other.parameters);
    }
};

inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos ||
           (source.find('#') == 0U && (source.length() == 7U || source.length() == 9U || source.length() == 11U ||
                                       source.length() == 13U || source.length() == 17U || source.length() == 21U));
}

using PaletteIdSpec = IdSpec;

using PaletteDisplayNameSpec =
    lumalink::json::spec::string<lumalink::json::opts::not_empty<"palette displayName is required">>;

using PaletteStopsSpec =
    lumalink::json::spec::string<lumalink::json::opts::not_empty<"palette stops are required">,
                                 lumalink::json::opts::pattern<paletteSourceLooksLikeStops, "^(?=.*[,|]).+$",
                                                               "palette stops must use the stop-string format">>;

inline std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                                  const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

using PaletteCatalogEntrySchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"kind", PaletteKindSpec>,
                                 lumalink::json::spec::field<"id", PaletteIdSpec>,
                                 lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

using StoppedPaletteCatalogEntrySchemaSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"kind", PaletteKindSpec>,
                                 lumalink::json::spec::field<"id", PaletteIdSpec>,
                                 lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
                                 lumalink::json::spec::field<"parameters", lumalink::json::spec::any<>>>;

class PaletteCatalogEntryCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst source, const lumalink::json::decode_state&)
    {
        static_assert(std::is_same_v<T, PaletteCatalogEntry>,
                      "PaletteCatalogEntryCodec only supports PaletteCatalogEntry");

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::error{.code = lumalink::json::error_code::unexpected_type,
                                                         .message = "expected object"});
        }

        const JsonObjectConst object = source.as<JsonObjectConst>();

        const auto kind = lumalink::json::deserialize<PaletteKind, PaletteKindSpec>(object["kind"]);
        if (!kind.has_value())
        {
            return std::unexpected(kind.error());
        }

        const auto id = lumalink::json::deserialize<std::string, PaletteIdSpec>(object["id"]);
        if (!id.has_value())
        {
            return std::unexpected(id.error());
        }

        const auto displayName =
            lumalink::json::deserialize<std::string, PaletteDisplayNameSpec>(object["displayName"]);
        if (!displayName.has_value())
        {
            return std::unexpected(displayName.error());
        }

        PaletteCatalogEntry entry;
        entry.kind = *kind;
        entry.id = std::move(*id);
        entry.displayName = std::move(*displayName);

        const JsonVariantConst stops = object["stops"];
        if (!stops.isNull())
        {
            const auto decodedStops = lumalink::json::deserialize<std::string, PaletteStopsSpec>(stops);
            if (!decodedStops.has_value())
            {
                return std::unexpected(decodedStops.error());
            }

            entry.stops = std::move(*decodedStops);
        }

        const JsonVariantConst parameters = object["parameters"];
        if (parameters.isNull())
        {
            entry.parameters = render::makeEmptyEffectParameterSchema();
        }
        else if (!parameters.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::error{.code = lumalink::json::error_code::unexpected_type,
                                                         .message = "palette parameter schema must be an object"});
        }
        else
        {
            entry.parameters = render::cloneJsonDocument(parameters);
        }

        return entry;
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteCatalogEntry>,
                      "PaletteCatalogEntryCodec only supports PaletteCatalogEntry");

        if (!isValidIdPattern(value.id))
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context, "palette id is invalid"));
        }

        if (value.displayName.empty())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context, "palette displayName is required"));
        }

        if (value.stops.has_value() &&
            (value.stops->empty() || !paletteSourceLooksLikeStops(std::string_view(*value.stops))))
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "palette stops must use the stop-string format"));
        }

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        object["kind"] = value.kind == PaletteKind::Generator ? "generator" : "stopped";
        object["id"] = value.id;
        object["displayName"] = value.displayName;

        if (value.stops.has_value())
        {
            object["stops"] = *value.stops;
        }
        else
        {
            object.remove("stops");
        }

        const JsonVariantConst parameterSchema = value.parameters.template as<JsonVariantConst>();
        if (parameterSchema.isNull())
        {
            object["parameters"] = JsonObject();
        }
        else if (!parameterSchema.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::validation_failed, state.context,
                "palette parameter schema must be an object"));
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
        parameterSchema["description"] = "JSON Schema document describing the palette parameter object.";
        return {};
    }
};

using PaletteCatalogEntrySpec =
    lumalink::json::spec::with_codec<PaletteCatalogEntrySchemaSpec, PaletteCatalogEntryCodec>;

struct StoppedPaletteCatalogEntryCodec
{
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst source, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteCatalogEntry>,
                      "StoppedPaletteCatalogEntryCodec only supports PaletteCatalogEntry");

        auto decoded = PaletteCatalogEntryCodec::decode<InnerSpec, T>(source, state);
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
        static_assert(std::is_same_v<T, PaletteCatalogEntry>,
                      "StoppedPaletteCatalogEntryCodec only supports PaletteCatalogEntry");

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

        return PaletteCatalogEntryCodec::encode<InnerSpec, T>(value, destination, state);
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        return PaletteCatalogEntryCodec::emit_schema<InnerSpec>(destination);
    }
};

using StoppedPaletteCatalogEntrySpec =
    lumalink::json::spec::with_codec<StoppedPaletteCatalogEntrySchemaSpec, StoppedPaletteCatalogEntryCodec>;

using PaletteCatalogSpec = lumalink::json::spec::array_of<PaletteCatalogEntrySpec>;

using PaletteIdListSpec = lumalink::json::spec::array_of<PaletteIdSpec>;

using HomepagePaletteCurationDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"paletteIds", PaletteIdListSpec>>;
using HomepagePaletteCurationSpec = PaletteIdListSpec;

class PaletteCatalogStore : public ICreatePalettes
{
  public:
    PaletteCatalogStore();
    explicit PaletteCatalogStore(ConfigurationManager& configManager);
    ~PaletteCatalogStore();

    std::vector<PaletteCatalogEntry> palettes() const;
    std::optional<PaletteCatalogEntry> findPalette(std::string_view paletteId) const;
    std::vector<std::string> homepagePaletteIds() const;
    RuntimePaletteHandle createPalette(std::string_view source) const override;
    bool
    registerPalette(std::string id, std::string displayName, JsonDocument parameterSchema,
                    RuntimePaletteFactory factory,
                    render::ParameterValidationCallback validateParameters = render::makeObjectParameterValidator());
    bool upsertPalette(std::string id, std::string displayName, std::string stops);
    bool removePalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

  private:
    struct PaletteRecord
    {
        PaletteCatalogEntry entry;
        render::ParameterValidationCallback validateParameters = render::makeObjectParameterValidator();
        RuntimePaletteFactory factory;
    };

    void ensureStoppedPalettesLoaded() const;
    std::vector<std::string> loadHomepageCuration() const;
    bool writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const;
    bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    bool paletteIdExists(std::string_view paletteId) const;

    ConfigurationManager* configManager_ = nullptr;
    mutable bool stoppedPalettesLoaded_ = false;
    mutable std::vector<PaletteRecord> registeredPaletteEntries_{};
};

} // namespace lumalink
