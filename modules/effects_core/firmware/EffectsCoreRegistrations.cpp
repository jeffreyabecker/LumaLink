#include "modules/effects_core/firmware/EffectsCoreRegistrations.h"

#include <cstdint>
#include <limits>
#include <utility>

#include "colors/palette/Generators.h"
#include "modules/effects_core/firmware/CatalogManager.h"
#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "modules/effects_core/firmware/effects/ColorLoopEffect.h"
#include "modules/effects_core/firmware/effects/ComplementOverlay.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "modules/effects_core/firmware/effects/FlickerOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInSpaceOverlay.h"
#include "modules/effects_core/firmware/effects/IntensityInTimeOverlay.h"
#include "modules/effects_core/firmware/effects/SparkleOverlay.h"
#include "modules/effects_core/firmware/effects/UpdatePalette.h"
#include "modules/effects_core/firmware/effects/WipeTravelEffect.h"

namespace lumalink::effects
{

namespace
{

namespace json = lumalink::json;
namespace spec = json::spec;
namespace schema_meta = json::schema_meta;

template <json::fixed_string Key, typename ValueSpec, typename... Options>
using field = spec::field<Key, ValueSpec, Options...>;

template <int64_t MinValue, int64_t MaxValue>
using PaletteIntegerSpec =
    spec::integer<json::opts::min_max_value<MinValue, MaxValue, "palette parameter is out of range">>;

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

using RainbowPaletteParameterSpec =
    spec::object<field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
                 field<"saturation", PaletteIntegerSpec<0, 255>, schema_meta::title<"Saturation">>,
                 field<"brightness", PaletteIntegerSpec<0, 255>, schema_meta::title<"Brightness">>,
                 field<"hue_offset", PaletteIntegerSpec<0, 255>, schema_meta::title<"Hue Offset">>>;

using TemporalRainbowPaletteParameterSpec = spec::object<
    field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
    field<"saturation", PaletteIntegerSpec<0, 255>, schema_meta::title<"Saturation">>,
    field<"brightness", PaletteIntegerSpec<0, 255>, schema_meta::title<"Brightness">>,
    field<"hue_offset", PaletteIntegerSpec<0, 255>, schema_meta::title<"Hue Offset">>,
    field<"step_index", PaletteIntegerSpec<0, std::numeric_limits<int32_t>::max()>, schema_meta::title<"Step Index">>>;

using RandomSmoothPaletteParameterSpec =
    spec::object<field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
                 field<"seed", PaletteIntegerSpec<0, std::numeric_limits<int32_t>::max()>, schema_meta::title<"Seed">>,
                 field<"progress_step", PaletteIntegerSpec<0, 255>, schema_meta::title<"Progress Step">>>;

using RandomCyclePaletteParameterSpec =
    spec::object<field<"stop_count", PaletteIntegerSpec<0, 255>, schema_meta::title<"Stop Count">>,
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

bool registerBuiltInPalettes(CatalogManager& catalogManager)
{
    return catalogManager.registerPalette(
               "lw.random-cycle", "Random Cycle",
               generateEffectParameterSchemaDocument<RandomCyclePaletteParameterSpec>(),
               makeRandomCyclePaletteFactory(),
               makeTypedParameterValidator<RandomCyclePaletteParameters, RandomCyclePaletteParameterSpec>()) &&
           catalogManager.registerPalette(
               "lw.random-smooth", "Random Smooth",
               generateEffectParameterSchemaDocument<RandomSmoothPaletteParameterSpec>(),
               makeRandomSmoothPaletteFactory(),
               makeTypedParameterValidator<RandomSmoothPaletteParameters, RandomSmoothPaletteParameterSpec>()) &&
           catalogManager.registerPalette(
               "lw.rainbow", "Rainbow", generateEffectParameterSchemaDocument<RainbowPaletteParameterSpec>(),
               makeRainbowPaletteFactory(),
               makeTypedParameterValidator<RainbowPaletteParameters, RainbowPaletteParameterSpec>()) &&
           catalogManager.registerPalette(
               "lw.temporal-rainbow", "Temporal Rainbow",
               generateEffectParameterSchemaDocument<TemporalRainbowPaletteParameterSpec>(),
               makeTemporalRainbowPaletteFactory(),
               makeTypedParameterValidator<TemporalRainbowPaletteParameters, TemporalRainbowPaletteParameterSpec>());
}

EffectRegistration makeFillRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::DefaultEffectId);
    registration.displayName = std::string(EffectsCoreModule::DefaultEffectDisplayName);
    registration.description =
        "Parameterized palette-fill fallback/default effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::DefaultEffectTags);
    registration.stageKind = EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<FillEffectSettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<FillEffectSettingsPublic, FillEffectSettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<FillEffect>(); };
    return registration;
}

EffectRegistration makeIntensityInTimeOverlayRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven time-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInTimeOverlayEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<IntensityInTimeOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<IntensityInTimeOverlaySettingsPublic, IntensityInTimeOverlaySettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr
    { return std::make_unique<IntensityInTimeOverlay>(); };
    return registration;
}

EffectRegistration makeWipeTravelRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::WipeTravelEffectId);
    registration.displayName = std::string(EffectsCoreModule::WipeTravelEffectDisplayName);
    registration.description =
        "Parameterized travelling transition effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::WipeTravelEffectTags);
    registration.stageKind = EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<WipeTravelEffectSettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<WipeTravelEffectSettingsPublic, WipeTravelEffectSettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<WipeTravelEffect>(); };
    return registration;
}

EffectRegistration makeColorLoopRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ColorLoopEffectId);
    registration.displayName = std::string(EffectsCoreModule::ColorLoopEffectDisplayName);
    registration.description =
        "Parameterized palette-space color cycling effect contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ColorLoopEffectTags);
    registration.stageKind = EffectStageKind::Source;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<ColorLoopSettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<ColorLoopSettingsPublic, ColorLoopSettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<ColorLoopEffect>(); };
    return registration;
}

EffectRegistration makeUpdatePaletteRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::UpdatePaletteEffectId);
    registration.displayName = std::string(EffectsCoreModule::UpdatePaletteEffectDisplayName);
    registration.description = "Palette-control effect that advances the runtime palette without mutating pixels, "
                               "contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::UpdatePaletteEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<UpdatePaletteSettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<UpdatePaletteSettingsPublic, UpdatePaletteSettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<UpdatePalette>(); };
    return registration;
}

EffectRegistration makeIntensityInSpaceOverlayRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectDisplayName);
    registration.description =
        "Waveform-driven space-domain intensity filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::IntensityInSpaceOverlayEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<IntensityInSpaceOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<IntensityInSpaceOverlaySettingsPublic, IntensityInSpaceOverlaySettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr
    { return std::make_unique<IntensityInSpaceOverlay>(); };
    return registration;
}

EffectRegistration makeSparkleOverlayRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::SparkleOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::SparkleOverlayEffectDisplayName);
    registration.description =
        "Deterministic sparkle/glitter filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::SparkleOverlayEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<SparkleOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<SparkleOverlaySettingsPublic, SparkleOverlaySettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<SparkleOverlay>(); };
    return registration;
}

EffectRegistration makeFlickerOverlayRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::FlickerOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::FlickerOverlayEffectDisplayName);
    registration.description =
        "Deterministic multi-envelope intensity flicker filter overlay contributed by the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::FlickerOverlayEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<FlickerOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<FlickerOverlaySettingsPublic, FlickerOverlaySettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<FlickerOverlay>(); };
    return registration;
}

EffectRegistration makeComplementOverlayRegistration()
{
    EffectRegistration registration;
    registration.id = std::string(EffectsCoreModule::ComplementOverlayEffectId);
    registration.displayName = std::string(EffectsCoreModule::ComplementOverlayEffectDisplayName);
    registration.description = "Foreground complement remap overlay with controllable blend strength contributed by "
                               "the built-in effects.core module";
    registration.tags = std::string(EffectsCoreModule::ComplementOverlayEffectTags);
    registration.stageKind = EffectStageKind::Filter;
    registration.getJsonSchema = []() -> JsonDocument
    { return generateEffectParameterSchemaDocument<ComplementOverlaySettingsPublicSpec>(); };
    registration.validateParameters =
        makeTypedParameterValidator<ComplementOverlaySettingsPublic, ComplementOverlaySettingsPublicSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<ComplementOverlay>(); };
    return registration;
}

bool registerModuleEffect(CatalogManager& catalogManager, const std::string_view sourceModule,
                          EffectRegistration registration)
{
    registration.sourceModule = std::string(sourceModule);
    return catalogManager.registerEffect(std::move(registration));
}

} // namespace

bool registerEffectsCoreCatalogEntries(CatalogManager& catalogManager, const std::string_view sourceModule)
{
    return registerBuiltInPalettes(catalogManager) &&
           registerModuleEffect(catalogManager, sourceModule, makeFillRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeIntensityInTimeOverlayRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeWipeTravelRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeColorLoopRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeUpdatePaletteRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeIntensityInSpaceOverlayRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeFlickerOverlayRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeComplementOverlayRegistration()) &&
           registerModuleEffect(catalogManager, sourceModule, makeSparkleOverlayRegistration());
}

} // namespace lumalink::effects
