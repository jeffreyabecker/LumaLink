#include "modules/http/firmware/HttpCatalogService.h"

namespace PicoLED
{

HttpCatalogService::HttpCatalogService(const EffectManager& effectManager,
                                       const PaletteCatalogStore& paletteCatalogStore)
    : effectManager_(effectManager), paletteCatalogStore_(paletteCatalogStore)
{
}

std::span<const Render::EffectRegistration> HttpCatalogService::effects() const
{
    return effectManager_.registrations();
}

std::span<const PaletteCatalogEntry> HttpCatalogService::palettes() const
{
    return paletteCatalogStore_.palettes();
}

uint64_t HttpCatalogService::paletteCatalogVersion() const
{
    return paletteCatalogStore_.catalogVersion();
}

} // namespace PicoLED