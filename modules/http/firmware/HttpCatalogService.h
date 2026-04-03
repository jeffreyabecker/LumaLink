#pragma once

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"

namespace PicoLED
{

class HttpCatalogService
{
  public:
    HttpCatalogService(const EffectManager& effectManager, const PaletteCatalogStore& paletteCatalogStore);

    [[nodiscard]] std::span<const Render::EffectRegistration> effects() const;
    [[nodiscard]] std::span<const PaletteCatalogEntry> palettes() const;
    [[nodiscard]] uint64_t paletteCatalogVersion() const;

  private:
    const EffectManager& effectManager_;
    const PaletteCatalogStore& paletteCatalogStore_;
};

} // namespace PicoLED