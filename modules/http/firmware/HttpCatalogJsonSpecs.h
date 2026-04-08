#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <json.h>

#include "kernel/EffectRegistrationJsonSpecs.h"
#include "kernel/PaletteCatalogStoreJsonSpecs.h"

namespace lumalink::http_catalog_json
{

struct EffectCatalogEntry
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    std::vector<render::EffectParameterDescriptor> parameters;

    [[nodiscard]] bool operator==(const EffectCatalogEntry& other) const = default;
};

struct EffectCatalogResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntry> effects;

    [[nodiscard]] bool operator==(const EffectCatalogResponse& other) const = default;
};

struct PaletteCatalogResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<PaletteCatalogEntry> palettes;

    [[nodiscard]] bool operator==(const PaletteCatalogResponse& other) const = default;
};

struct StoppedPaletteListResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<StoppedPaletteRecord> palettes;

    [[nodiscard]] bool operator==(const StoppedPaletteListResponse& other) const = default;
};

struct StoppedPaletteItemResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    StoppedPaletteRecord palette;

    [[nodiscard]] bool operator==(const StoppedPaletteItemResponse& other) const = default;
};

struct StoppedPaletteMutationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string paletteId;

    [[nodiscard]] bool operator==(const StoppedPaletteMutationResponse& other) const = default;
};

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

    [[nodiscard]] bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

struct HomepagePaletteCurationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<std::string> paletteIds;

    [[nodiscard]] bool operator==(const HomepagePaletteCurationResponse& other) const = default;
};

using EffectCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

using EffectCatalogResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"catalogVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"effects", lumalink::json::spec::array_of<EffectCatalogEntrySpec>>>;

using PaletteCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

using PaletteCatalogResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"palettes", lumalink::json::spec::array_of<PaletteCatalogEntrySpec>>>;

using StoppedPaletteListResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"palettes", lumalink::json::spec::array_of<StoppedPaletteRecordSpec>>>;

using StoppedPaletteItemResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"palette", StoppedPaletteRecordSpec>>;

using StoppedPaletteMutationRequestSpec = StoppedPaletteRecordSpec;

using StoppedPaletteMutationResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"paletteId", lumalink::json::spec::string<>>>;

using HomepagePaletteCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using HomepagePaletteCurationResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

} // namespace lumalink::http_catalog_json