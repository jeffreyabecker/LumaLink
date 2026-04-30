#pragma once

#include <LumaLinkJson.h>

#include <cstdint>

#include "modules/effects_core/firmware/effects/EffectSettingsNormalization.h"
#include "modules/effects_core/firmware/effects/TypedEffect.h"

namespace lumalink::effects
{

struct UpdatePaletteSettingsPublic
{
    uint32_t paletteStep = 1U;
};

struct UpdatePaletteSettingsNormalized
{
    uint32_t paletteStep = 1U;
};

using UpdatePaletteSettingsPublicSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"paletteStep", lumalink::json::spec::integer<>>>;

using UpdatePaletteSettingsNormalizationSpec = lumalink::effects::normalization::spec<
    lumalink::effects::normalization::clamp<uint32_t, 0U, lumalink::PaletteDomainMaxIndex>>;

using UpdatePaletteEffectBase = TypedEffect<UpdatePaletteSettingsPublic, UpdatePaletteSettingsPublicSpec,
                                            UpdatePaletteSettingsNormalized, UpdatePaletteSettingsNormalizationSpec>;

class UpdatePalette : public UpdatePaletteEffectBase
{
  public:
    using UpdatePaletteEffectBase::setParameters;

    static constexpr uint32_t SyncTypeCode = 0x55504450u;
    static constexpr uint32_t ScheduleHintTicks = 1U;

    UpdatePalette() = default;

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const render::EffectRenderingContext&) const override { return ScheduleHintTicks; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, RuntimePaletteInterface& palette,
                      const render::EffectRenderingContext&) override
    {
        palette.update(settings_.paletteStep);
    }
};

} // namespace lumalink::effects