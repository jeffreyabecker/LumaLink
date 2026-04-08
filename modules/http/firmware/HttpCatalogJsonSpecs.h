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

struct HomepagePaletteCurationRequest
{
    std::vector<std::string> paletteIds;

    [[nodiscard]] bool operator==(const HomepagePaletteCurationRequest& other) const = default;
};

using EffectCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"sourceModule", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

using EffectCatalogSpec = lumalink::json::spec::array_of<EffectCatalogEntrySpec>;

using PaletteCatalogEntrySpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"parameters", lumalink::json::spec::array_of<render::EffectParameterDescriptorSpec>>>;

using PaletteCatalogSpec = lumalink::json::spec::array_of<PaletteCatalogEntrySpec>;

using StoppedPaletteListSpec = lumalink::json::spec::array_of<StoppedPaletteRecordSpec>;

using StoppedPaletteItemSpec = StoppedPaletteRecordSpec;

using StoppedPaletteMutationRequestSpec = StoppedPaletteRecordSpec;

using StoppedPaletteIdSpec = lumalink::json::spec::string<>;

using HomepagePaletteCurationRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using HomepagePaletteCurationSpec = lumalink::json::spec::array_of<lumalink::json::spec::string<>>;

} // namespace lumalink::http_catalog_json