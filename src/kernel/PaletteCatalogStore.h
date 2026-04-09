#pragma once

#include <LumaLinkJson.h>

#include <optional>
#include <span>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"
#include "kernel/EffectRegistration.h"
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

    [[nodiscard]] bool operator==(const HomepagePaletteCurationDocument& other) const = default;
};
struct PaletteCatalogEntry
{
    PaletteKind kind = PaletteKind::Stopped;
    std::string id;
    std::string displayName;
    std::optional<std::string> stops = std::nullopt;
    std::vector<render::EffectParameterDescriptor> parameters{};

    [[nodiscard]] bool operator==(const PaletteCatalogEntry& other) const = default;
};

[[nodiscard]] inline bool paletteSourceLooksLikeStops(const std::string_view source)
{
    return source.find(',') != std::string_view::npos || source.find('|') != std::string_view::npos;
}

[[nodiscard]] inline std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                                                const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

using PaletteCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"kind", PaletteKindSpec>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"stops", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;
using PaletteCatalogSpec = lumalink::json::spec::array_of<PaletteCatalogEntrySpec>;

using PaletteIdListSpec = lumalink::json::spec::array_of<lumalink::json::spec::string<>>;

using HomepagePaletteCurationDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"paletteIds", PaletteIdListSpec>>;
using StoppedPaletteListSpec = lumalink::json::spec::array_of<PaletteCatalogEntrySpec>;
using StoppedPaletteIdSpec = lumalink::json::spec::string<>;
using HomepagePaletteCurationSpec = PaletteIdListSpec;

class ICreatePalettes
{
  public:
    virtual ~ICreatePalettes() = default;
    virtual RuntimePaletteHandle createPalette(std::string_view source) const = 0;
};

class PaletteCatalogStore : public ICreatePalettes
{
  public:
    PaletteCatalogStore();
    explicit PaletteCatalogStore(ConfigurationManager& configManager);
    ~PaletteCatalogStore();

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] std::vector<PaletteCatalogEntry> palettes() const;
    [[nodiscard]] const PaletteCatalogEntry* findPalette(std::string_view paletteId) const;
    [[nodiscard]] std::vector<PaletteCatalogEntry> stoppedPalettes() const;
    [[nodiscard]] std::optional<PaletteCatalogEntry> findStoppedPalette(std::string_view paletteId) const;
    [[nodiscard]] std::span<const std::string> homepagePaletteIds() const;
    [[nodiscard]] RuntimePaletteHandle createPalette(std::string_view source) const override;
    bool registerPalette(std::string id, std::string displayName,
                         std::vector<render::EffectParameterDescriptor> parameters, RuntimePaletteFactory factory);
    bool upsertStoppedPalette(std::string id, std::string displayName, std::string stops);
    bool removeStoppedPalette(std::string_view paletteId);
    bool setHomepagePaletteIds(std::vector<std::string> paletteIds);

  private:
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteId(std::string_view id);
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteDisplayName(std::string_view displayName);
    [[nodiscard]] static std::optional<std::string> validateStoppedPaletteStops(std::string_view stops);
    [[nodiscard]] bool loadStoppedPalettes();
    [[nodiscard]] bool loadHomepageCuration();
    [[nodiscard]] bool writeStoppedPaletteEntry(const PaletteCatalogEntry& record) const;
    [[nodiscard]] bool writeHomepageCurationDocument(const std::vector<std::string>& paletteIds) const;
    void normalizeHomepagePaletteIds(std::vector<std::string>& paletteIds) const;
    [[nodiscard]] bool paletteIdExists(std::string_view paletteId) const;
        [[nodiscard]] const PaletteCatalogEntry* findPaletteEntry(std::string_view paletteId) const;
        [[nodiscard]] PaletteCatalogEntry* findPaletteEntry(std::string_view paletteId);
    [[nodiscard]] bool registerPaletteInternal(std::string id, std::string displayName,
                                               std::vector<render::EffectParameterDescriptor> parameters,
                                               RuntimePaletteFactory factory);
    [[nodiscard]] RuntimePaletteHandle createRegisteredPalette(std::string_view paletteId) const;

        struct PaletteRecord
    {
        PaletteCatalogEntry entry;
        RuntimePaletteFactory factory;
    };

    ConfigurationManager* configManager_ = nullptr;
        std::vector<PaletteRecord> paletteEntries_{};
    std::vector<std::string> homepagePaletteIds_{};
    bool initialized_ = false;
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