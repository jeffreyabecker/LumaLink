#pragma once

#include <string_view>

namespace lumalink::effects
{

class CatalogManager;

bool registerEffectsCoreCatalogEntries(CatalogManager& catalogManager, std::string_view sourceModule);

} // namespace lumalink::effects
