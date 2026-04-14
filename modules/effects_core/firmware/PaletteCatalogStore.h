#pragma once

#include <LumaLinkJson.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ConfigurationManager.h"
#include "ICreatePalettes.h"
#include "IdSpec.h"
#include "EffectRegistration.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

enum class PaletteKind : uint8_t
{
    Generator,
    Stopped,
};

using PaletteKindSpec = lumalink::json::spec::enum_string<PaletteKind>;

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
    std::vector<render::EffectParameterDescriptor> parameters{};

    bool operator==(const PaletteCatalogEntry& other) const = default;
};

inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos;
}

using PaletteIdSpec = IdSpec;

using PaletteDisplayNameSpec =
    lumalink::json::spec::string<lumalink::json::opts::not_empty<"palette displayName is required">>;

using PaletteStopsSpec = lumalink::json::spec::string<
    lumalink::json::opts::not_empty<"palette stops are required">,
    lumalink::json::opts::pattern<paletteSourceLooksLikeStops,
                                  "^(?=.*[,|]).+$",
                                  "palette stops must use the stop-string format">>;

inline std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                                  const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

using PaletteCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"kind", PaletteKindSpec>,
    lumalink::json::spec::field<"id", PaletteIdSpec>,
    lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
    lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

using StoppedPaletteCatalogEntrySchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"kind", PaletteKindSpec>,
    lumalink::json::spec::field<"id", PaletteIdSpec>,
    lumalink::json::spec::field<"displayName", PaletteDisplayNameSpec>,
    lumalink::json::spec::field<"stops", lumalink::json::spec::optional<PaletteStopsSpec>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

struct StoppedPaletteCatalogEntryCodec
{
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst source, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, PaletteCatalogEntry>,
                      "StoppedPaletteCatalogEntryCodec only supports PaletteCatalogEntry");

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

        return lumalink::json::encoder<InnerSpec, T>::encode(value, destination, state);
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
    bool registerPalette(std::string id, std::string displayName,
                         std::vector<render::EffectParameterDescriptor> parameters, RuntimePaletteFactory factory);
    bool upsertPalette(std::string id, std::string displayName, std::string stops);
    bool removePalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

  private:
        struct PaletteRecord
        {
                PaletteCatalogEntry entry;
                RuntimePaletteFactory factory;
        };

    std::vector<PaletteCatalogEntry> loadStoppedPalettes() const;
    std::optional<PaletteCatalogEntry> loadStoppedPalette(std::string_view paletteId) const;
    std::vector<std::string> loadHomepageCuration() const;
    bool writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const;
    bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    bool paletteIdExists(std::string_view paletteId) const;
    const PaletteRecord* findRegisteredPalette(std::string_view paletteId) const;
    bool registerPaletteInternal(std::string id, std::string displayName,
                                 std::vector<render::EffectParameterDescriptor> parameters,
                                 RuntimePaletteFactory factory);
    RuntimePaletteHandle createRegisteredPalette(std::string_view paletteId) const;

    ConfigurationManager* configManager_ = nullptr;
    std::vector<PaletteRecord> registeredPaletteEntries_{};
};

} // namespace lumalink

template <> struct lumalink::json::traits::enum_strings<lumalink::PaletteKind>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::PaletteKind>, 2> values{{
        {"generator", lumalink::PaletteKind::Generator},
        {"stopped", lumalink::PaletteKind::Stopped},
    }};
};

template <> struct lumalink::json::traits::object_fields<lumalink::PaletteCatalogEntry>
{
    static constexpr auto members =
        std::make_tuple(&lumalink::PaletteCatalogEntry::kind, &lumalink::PaletteCatalogEntry::id,
                        &lumalink::PaletteCatalogEntry::displayName, &lumalink::PaletteCatalogEntry::stops,
                        &lumalink::PaletteCatalogEntry::parameters);
};

template <> struct lumalink::json::traits::object_fields<lumalink::HomepagePaletteCurationDocument>
{
    static constexpr auto members = std::make_tuple(&lumalink::HomepagePaletteCurationDocument::schemaVersion,
                                                    &lumalink::HomepagePaletteCurationDocument::kind,
                                                    &lumalink::HomepagePaletteCurationDocument::paletteIds);
};