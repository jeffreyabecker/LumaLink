#pragma once

#include <cstdint>
#include <memory>
#include "colors/Color.h"
#include "core/PixelView.h"
#include "render/EffectParameters.h"
#include "render/RuntimePaletteTypes.h"
#include <LumaLinkJson.h>


namespace lumalink::render
{

class BaseEffect
{
  public:
    virtual ~BaseEffect() = default;

     virtual uint32_t typeCode() const = 0;

    virtual void resetRuntimeState()
    {
        renderedFrames_ = 0;
        lastRenderSequence_ = 0;
        initialized_ = false;
    }
    virtual void syncTo(BaseEffect& target) const
    {
        if (this == &target || typeCode() != target.typeCode())
        {
            return;
        }

        syncRuntimeStateTo(target);
    }
    virtual void setParameters(const EffectParameterSet& parameters, EffectRenderingContext& context) {}
    virtual void setParametersJson(JsonDocument& json, EffectRenderingContext& context) { (void)json; (void)context; }

    void render(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                const EffectRenderingContext& timingContext)
    {
        if (!initialized_)
        {
            initialized_ = true;
            onBegin(pixels, palette);
        }

        renderEffect(pixels, palette, timingContext);

        lastRenderSequence_ = timingContext.renderSequence;
        ++renderedFrames_;
    }

    // Returns the number of ticks to wait before the next eligible render.
    // The default implementation returns 1 (render every tick).
    // Skip-safe effects override this to return a rate-derived hint for efficiency.
     virtual uint32_t computeScheduleHint(const EffectRenderingContext&) const { return 1U; }

  protected:
    void syncRuntimeStateTo(BaseEffect& target) const
    {
        target.renderedFrames_ = renderedFrames_;
        target.lastRenderSequence_ = lastRenderSequence_;
        target.initialized_ = initialized_;
    }

    virtual void onBegin(lw::PixelView<lw::Color>&, RuntimePaletteInterface&) {}

    virtual void renderEffect(lw::PixelView<lw::Color>& pixels, RuntimePaletteInterface& palette,
                              const EffectRenderingContext& timingContext) = 0;

    uint32_t renderedFrames_ = 0;
    uint32_t lastRenderSequence_ = 0;
    bool initialized_ = false;
};
class NilEffect : public BaseEffect
{
  public:
     uint32_t typeCode() const override { return 0; }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, RuntimePaletteInterface&, const EffectRenderingContext&) override {}
};

template <typename TEffectSettings, typename TEffectSettingsSpec>
class TypedSettingsEffect : public BaseEffect
{
  public:
    using EffectSettings = TEffectSettings;

    void setParametersJson(JsonDocument& json, EffectRenderingContext& context) override
    {
      auto settings = lumalink::json::deserialize<EffectSettings, TEffectSettingsSpec>(json);
      if(settings.has_value())
      {
          settings_ = settings.value();
      }
      else
      {
          // Handle deserialization error (e.g., log it)
      }
    }
    EffectSettings settings() const { return settings_; }   
  protected:
    EffectSettings settings_;

};

using BaseEffectPtr = std::unique_ptr<BaseEffect>;

} // namespace lumalink::render