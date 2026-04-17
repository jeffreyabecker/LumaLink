#include "modules/effects_core/firmware/EffectsCoreModule.h"

#include <cstdint>
#include <limits>
#include <utility>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "ConfigurationManager.h"
#include "RenderingManager.h"
#include "module/ServiceRegistry.h"
#include "modules/effects_core/firmware/EffectManager.h"
#include "modules/effects_core/firmware/PaletteCatalogStore.h"
#include "modules/effects_core/firmware/api/CatalogController.h"
#include "modules/effects_core/firmware/api/SceneController.h"
#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "modules/effects_core/firmware/effects/ComplementOverlay.h"
#include "modules/effects_core/firmware/effects/FlickerOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInTimeOverlay.h"
#include "modules/effects_core/firmware/effects/SparkleOverlay.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "modules/effects_core/firmware/effects/WaveformEngine.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"
#include "render/OutputFactory.h"
#include "render/RuntimePaletteTypes.h"

namespace lumalink
{

namespace EffectParameters = effects;
namespace json = lumalink::json;

namespace
{

namespace spec = json::spec;
namespace schema_meta = json::schema_meta;

template <json::fixed_string Key, typename ValueSpec, typename... Options>
using field = spec::field<Key, ValueSpec, Options...>;

template <int64_t MinValue, int64_t MaxValue>
using PaletteIntegerSpec = spec::integer<json::opts::min_max_value<MinValue, MaxValue, "palette parameter is out of range">>;

 RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<lw::Color>>();
        return palette;
    };
}

 RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<lw::Color>>();
        return palette;
    };
}

using RainbowPaletteParameterSpec = spec::object<
    field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
    field<"saturation", PaletteIntegerSpec<0, 255>, schema_meta::title<"Saturation">>,
    field<"brightness", PaletteIntegerSpec<0, 255>, schema_meta::title<"Brightness">>,
    field<"hue_offset", PaletteIntegerSpec<0, 255>, schema_meta::title<"Hue Offset">>>;

using TemporalRainbowPaletteParameterSpec = spec::object<
    field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
    field<"saturation", PaletteIntegerSpec<0, 255>, schema_meta::title<"Saturation">>,
    field<"brightness", PaletteIntegerSpec<0, 255>, schema_meta::title<"Brightness">>,
    field<"hue_offset", PaletteIntegerSpec<0, 255>, schema_meta::title<"Hue Offset">>,
    field<"step_index", PaletteIntegerSpec<0, std::numeric_limits<int32_t>::max()>, schema_meta::title<"Step Index">>>;

using RandomSmoothPaletteParameterSpec = spec::object<
    field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
    field<"seed", PaletteIntegerSpec<0, std::numeric_limits<int32_t>::max()>, schema_meta::title<"Seed">>,
    field<"progress_step", PaletteIntegerSpec<0, 255>, schema_meta::title<"Progress Step">>>;

using RandomCyclePaletteParameterSpec = spec::object<
    field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
    field<"seed", PaletteIntegerSpec<0, std::numeric_limits<int32_t>::max()>, schema_meta::title<"Seed">>,
    field<"cycle_step", PaletteIntegerSpec<0, 255>, schema_meta::title<"Cycle Step">>>;

struct RainbowPaletteParameters
{
    int32_t stop_count = 0;
    int32_t saturation = 0;
    int32_t brightness = 0;
    int32_t hue_offset = 0;
};

struct TemporalRainbowPaletteParameters
{
    int32_t stop_count = 0;
    int32_t saturation = 0;
    int32_t brightness = 0;
    int32_t hue_offset = 0;
    int32_t step_index = 0;
};

struct RandomSmoothPaletteParameters
{
    int32_t stop_count = 0;
    int32_t seed = 0;
    int32_t progress_step = 0;
};

struct RandomCyclePaletteParameters
{
    int32_t stop_count = 0;
    int32_t seed = 0;
    int32_t cycle_step = 0;
};

 bool registerBuiltInPalettes(PaletteCatalogStore& paletteCatalogStore)
{
    return paletteCatalogStore.registerPalette(
               "lw.random-cycle", "Random Cycle",
               render::generateEffectParameterSchemaDocument<RandomCyclePaletteParameterSpec>(),
               makeRandomCyclePaletteFactory(),
               render::makeTypedParameterValidator<RandomCyclePaletteParameters, RandomCyclePaletteParameterSpec>()) &&
           paletteCatalogStore.registerPalette(
               "lw.random-smooth", "Random Smooth",
               render::generateEffectParameterSchemaDocument<RandomSmoothPaletteParameterSpec>(),
               makeRandomSmoothPaletteFactory(),
               render::makeTypedParameterValidator<RandomSmoothPaletteParameters, RandomSmoothPaletteParameterSpec>()) &&
           paletteCatalogStore.registerPalette(
               "lw.rainbow", "Rainbow",
               render::generateEffectParameterSchemaDocument<RainbowPaletteParameterSpec>(),
               makeRainbowPaletteFactory(),
               render::makeTypedParameterValidator<RainbowPaletteParameters, RainbowPaletteParameterSpec>()) &&
           paletteCatalogStore.registerPalette(
               "lw.temporal-rainbow", "Temporal Rainbow",
               render::generateEffectParameterSchemaDocument<TemporalRainbowPaletteParameterSpec>(),
               makeTemporalRainbowPaletteFactory(),
               render::makeTypedParameterValidator<TemporalRainbowPaletteParameters, TemporalRainbowPaletteParameterSpec>());
}

render::EffectRegistration makeFillRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::DefaultEffectId);
    registration.displayName = std::string(EffectsCoreModule::DefaultEffectDisplayName);
    registration.description =
        "Parameterized palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::DefaultEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::FillEffectSettingsPublicSpec>(); };
    registration.validateParameters =
        render::makeTypedParameterValidator<effects::FillEffectSettingsPublic, effects::FillEffectSettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::FillEffect>(); };
    return registration;
}

render::EffectRegistration makeIntensityInTimeOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven time-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::IntensityInTimeOverlaySettingsPublicSpec>(); };
    registration.validateParameters = render::makeTypedParameterValidator<effects::IntensityInTimeOverlaySettingsPublic,
                                                                          effects::IntensityInTimeOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::IntensityInTimeOverlay>(); };
    return registration;
}

render::EffectRegistration makeWipeTravelRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::WipeTravelEffectId);
    registration.displayName = std::string(EffectsCoreModule::WipeTravelEffectDisplayName);
    registration.description =
        "Parameterized travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::WipeTravelEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::WipeTravelEffectSettingsPublicSpec>(); };
    registration.validateParameters = render::makeTypedParameterValidator<effects::WipeTravelEffectSettingsPublic,
                                                                          effects::WipeTravelEffectSettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::WipeTravelEffect>(); };
    return registration;
}

render::EffectRegistration makeColorLoopRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ColorLoopEffectId);
    registration.displayName = std::string(EffectsCoreModule::ColorLoopEffectDisplayName);
    registration.description =
        "Parameterized palette-space color cycling effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ColorLoopEffectTags);
    registration.stageKind = render::EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::ColorLoopSettingsPublicSpec>(); };
    registration.validateParameters =
        render::makeTypedParameterValidator<effects::ColorLoopSettingsPublic, effects::ColorLoopSettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::ColorLoopEffect>(); };
    return registration;
}

render::EffectRegistration makeIntensityInSpaceOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven space-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::IntensityInSpaceOverlaySettingsPublicSpec>(); };
    registration.validateParameters = render::makeTypedParameterValidator<effects::IntensityInSpaceOverlaySettingsPublic,
                                                                          effects::IntensityInSpaceOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr
    { return std::make_unique<effects::IntensityInSpaceOverlay>(); };
    return registration;
}

render::EffectRegistration makeSparkleOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::SparkleOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::SparkleOverlayEffectDisplayName);
    registration.description =
        "Deterministic sparkle/glitter filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::SparkleOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::SparkleOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        render::makeTypedParameterValidator<effects::SparkleOverlaySettingsPublic, effects::SparkleOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::SparkleOverlay>(); };
    return registration;
}

render::EffectRegistration makeFlickerOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::FlickerOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::FlickerOverlayEffectDisplayName);
    registration.description =
        "Deterministic multi-envelope intensity flicker filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::FlickerOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::FlickerOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        render::makeTypedParameterValidator<effects::FlickerOverlaySettingsPublic, effects::FlickerOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::FlickerOverlay>(); };
    return registration;
}

render::EffectRegistration makeComplementOverlayRegistration()
{
    render::EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ComplementOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::ComplementOverlayEffectDisplayName);
    registration.description = "Foreground complement remap overlay with controllable blend strength contributed by "
                               "the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ComplementOverlayEffectTags);
    registration.stageKind = render::EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return render::generateEffectParameterSchemaDocument<effects::ComplementOverlaySettingsPublicSpec>(); };
    registration.validateParameters = render::makeTypedParameterValidator<effects::ComplementOverlaySettingsPublic,
                                                                          effects::ComplementOverlaySettingsPublicSpec>();
    registration.factory = []() -> render::BaseEffectPtr { return std::make_unique<effects::ComplementOverlay>(); };
    return registration;
}

 bool registerModuleEffect(EffectManager& effectManager, const std::string_view sourceModule,
                                        render::EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return effectManager.registerEffect(std::move(registration));
}

} // namespace

EffectsCoreModule::EffectsCoreModule(Logger& logger) : Module(ModuleName, false), logger_(logger)
{
}

EffectsCoreModule::~EffectsCoreModule() = default;

bool EffectsCoreModule::initialize(ServiceRegistry& services)
{
    if (effectManager_ == nullptr)
    {
        effectManager_ = std::make_unique<EffectManager>();
    }

    if (paletteCatalogStore_ == nullptr)
    {
        ConfigurationManager* configurationManager =
            services.find<ConfigurationManager>(ServiceRegistry::ConfigurationManagerServiceTag);
        if (configurationManager == nullptr)
        {
            return false;
        }

        paletteCatalogStore_ = std::make_unique<PaletteCatalogStore>(*configurationManager);
    }

    publishOwnedServices(services);
    return true;
}

bool EffectsCoreModule::configure(ServiceRegistry& services)
{
    if (!initialize(services))
    {
        return false;
    }

    if (!registerBuiltInPalettes(*paletteCatalogStore_))
    {
        return false;
    }

    if (effectManager_ == nullptr)
    {
        return false;
    }

    publishOwnedServices(services);

    if (!registerModuleEffect(*effectManager_, name(), makeFillRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeIntensityInTimeOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeWipeTravelRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeColorLoopRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeIntensityInSpaceOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeFlickerOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeComplementOverlayRegistration()))
    {
        return false;
    }

    if (!registerModuleEffect(*effectManager_, name(), makeSparkleOverlayRegistration()))
    {
        return false;
    }

    if (routesRegistered_)
    {
        return true;
    }

    auto* httpConfig = services.find<lumalink::http::server::WebServerConfig>(ServiceRegistry::HttpServerConfigServiceTag);
    auto* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    auto* sceneManager = services.find<SceneManager>(ServiceRegistry::SceneManagerServiceTag);
    auto* sceneApplicationService =
        services.find<SceneApplicationService>(ServiceRegistry::SceneApplicationServiceTag);
    auto* openApiBuilder = services.find<module::http::openapi::OpenApiBuilder>(ServiceRegistry::HttpOpenApiAccessorServiceTag);

    if (httpConfig == nullptr || renderingManager == nullptr || sceneManager == nullptr ||
        sceneApplicationService == nullptr)
    {
        return false;
    }

    renderingManager->bindEffectManager(*effectManager_);
    sceneApplicationService->bindEffectManager(*effectManager_);

    if (catalogController_ == nullptr)
    {
        catalogController_ = std::make_unique<module::http::CatalogController>(*effectManager_, *paletteCatalogStore_);
    }

    if (sceneController_ == nullptr)
    {
        sceneController_ = std::make_unique<module::http::SceneController>(*sceneManager, *sceneApplicationService);
    }

    routesRegistered_ = catalogController_->setup(*httpConfig, openApiBuilder) &&
                        sceneController_->setup(*httpConfig, openApiBuilder);
    return routesRegistered_;
}

void EffectsCoreModule::shutdown(ServiceRegistry&)
{
    sceneController_.reset();
    catalogController_.reset();
    routesRegistered_ = false;
}

void EffectsCoreModule::publishOwnedServices(ServiceRegistry& services) const
{
    services.set(ServiceRegistry::EffectManagerServiceTag, effectManager_.get());
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, paletteCatalogStore_.get());
    services.set(ServiceRegistry::IFindEffectRegistrationsServiceTag,
                 static_cast<IFindEffectRegistrations*>(effectManager_.get()));
    services.set(ServiceRegistry::ICreatePalettesServiceTag, static_cast<ICreatePalettes*>(paletteCatalogStore_.get()));
}

} // namespace lumalink