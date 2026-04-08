#pragma once

#include <LumaLinkJson.h>

#include "kernel/PaletteCatalogStore.h"

namespace lumalink
{

using StoppedPaletteRecordSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::string<>>>;

using StoppedPaletteDocumentSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"stops", lumalink::json::spec::string<>>>;

using HomepagePaletteCurationDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"paletteIds", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

} // namespace lumalink