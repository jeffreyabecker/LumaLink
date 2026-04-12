#pragma once

#include <memory>

#include "module/Module.h"

namespace lumalink
{
namespace module::http
{
class CatalogController;
class RenderingController;
class RenderingService;
class SceneController;
} // namespace module::http

class ConfigurationManager;
class EffectManager;
class PaletteCatalogStore;

class EffectsCoreModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "effects.core";
    static constexpr std::string_view DefaultEffectId = "effects.core.default";
    static constexpr std::string_view DefaultEffectDisplayName = "Fill";
    static constexpr std::string_view DefaultEffectTags = "core,default,fallback,fill";
    static constexpr std::string_view IntensityInTimeOverlayEffectId = "effects.core.intensity-in-time-overlay";
    static constexpr std::string_view IntensityInTimeOverlayEffectDisplayName = "Intensity In Time Overlay";
    static constexpr std::string_view IntensityInTimeOverlayEffectTags = "core,overlay,intensity,time,waveform";
    static constexpr std::string_view WipeTravelEffectId = "effects.core.wipe-travel";
    static constexpr std::string_view WipeTravelEffectDisplayName = "Wipe Travel";
    static constexpr std::string_view WipeTravelEffectTags = "core,motion,transition,wipe,travel";
    static constexpr std::string_view ColorLoopEffectId = "effects.core.colorloop";
    static constexpr std::string_view ColorLoopEffectDisplayName = "ColorLoop";
    static constexpr std::string_view ColorLoopEffectTags = "core,color,cycle";
    static constexpr std::string_view IntensityInSpaceOverlayEffectId = "effects.core.intensity-in-space-overlay";
    static constexpr std::string_view IntensityInSpaceOverlayEffectDisplayName = "Intensity In Space Overlay";
    static constexpr std::string_view IntensityInSpaceOverlayEffectTags = "core,overlay,intensity,space,waveform";
    static constexpr std::string_view FlickerOverlayEffectId = "effects.core.flicker-overlay";
    static constexpr std::string_view FlickerOverlayEffectDisplayName = "Flicker Overlay";
    static constexpr std::string_view FlickerOverlayEffectTags = "core,overlay,flicker,intensity,atmosphere";
    static constexpr std::string_view ComplementOverlayEffectId = "effects.core.complement-overlay";
    static constexpr std::string_view ComplementOverlayEffectDisplayName = "Complement Overlay";
    static constexpr std::string_view ComplementOverlayEffectTags = "core,overlay,color,complement,invert";
    static constexpr std::string_view SparkleOverlayEffectId = "effects.core.sparkle-overlay";
    static constexpr std::string_view SparkleOverlayEffectDisplayName = "Sparkle Overlay";
    static constexpr std::string_view SparkleOverlayEffectTags = "core,overlay,sparkle,glitter";
    static constexpr std::string_view CatalogBoundary =
        "Baseline fallback plus all planned first-party 1D effects, organized in the UI by registration tags";

    EffectsCoreModule();
    ~EffectsCoreModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    void publishOwnedServices(ServiceRegistry& services) const;

    std::unique_ptr<EffectManager> effectManager_{};
    std::unique_ptr<PaletteCatalogStore> paletteCatalogStore_{};
    std::unique_ptr<module::http::RenderingService> renderingService_{};
    std::unique_ptr<module::http::RenderingController> renderingController_{};
    std::unique_ptr<module::http::CatalogController> catalogController_{};
    std::unique_ptr<module::http::SceneController> sceneController_{};
    bool routesRegistered_ = false;
};

} // namespace lumalink