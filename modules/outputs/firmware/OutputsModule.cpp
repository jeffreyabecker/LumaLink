#include "modules/outputs/firmware/OutputsModule.h"

#include <limits>

#include "kernel/PaletteCatalogStore.h"
#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"
#include "render/OutputFactory.h"
#include "modules/outputs/firmware/DebugOnlyOutput.h"
#if LUMALINK_PLATFORM_ARDUINO
#include "modules/outputs/firmware/platform/arduino/ClockedOutput.h"
#include "modules/outputs/firmware/platform/arduino/LightOutput.h"
#include "modules/outputs/firmware/platform/arduino/OneWireOutput.h"
#endif
namespace lumalink
{

namespace
{

[[nodiscard]] RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<lw::Color>>();
        return palette;
    };
}

[[nodiscard]] render::EffectParameterDescriptor
makeIntegerPaletteParameter(const std::string_view id, const std::string_view displayName,
                            const render::EffectParameterControlType controlType, const int32_t initialValue,
                            const int32_t minValue, const int32_t maxValue)
{
    render::EffectParameterDescriptor descriptor;
    descriptor.id = std::string(id);
    descriptor.displayName = std::string(displayName);
    descriptor.valueType = render::EffectParameterValueType::Integer;
    descriptor.controlType = controlType;
    descriptor.initialValue = initialValue;
    descriptor.minValue = minValue;
    descriptor.maxValue = maxValue;
    return descriptor;
}

[[nodiscard]] std::vector<render::EffectParameterDescriptor> makeRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", render::EffectParameterControlType::Slider, 0, 0, 255),
    };
}

[[nodiscard]] std::vector<render::EffectParameterDescriptor> makeTemporalRainbowPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 16, 0,
                                    255),
        makeIntegerPaletteParameter("saturation", "Saturation", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("brightness", "Brightness", render::EffectParameterControlType::Slider, 255, 0,
                                    255),
        makeIntegerPaletteParameter("hue_offset", "Hue Offset", render::EffectParameterControlType::Slider, 0, 0, 255),
        makeIntegerPaletteParameter("step_index", "Step Index", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
    };
}

[[nodiscard]] std::vector<render::EffectParameterDescriptor> makeRandomSmoothPaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 8, 0, 255),
        makeIntegerPaletteParameter("seed", "Seed", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("progress_step", "Progress Step", render::EffectParameterControlType::Slider, 12, 0,
                                    255),
    };
}

[[nodiscard]] std::vector<render::EffectParameterDescriptor> makeRandomCyclePaletteParameters()
{
    return {
        makeIntegerPaletteParameter("stop_count", "Stop Count", render::EffectParameterControlType::Numeric, 8, 0, 255),
        makeIntegerPaletteParameter("seed", "Seed", render::EffectParameterControlType::Numeric, 0, 0,
                                    std::numeric_limits<int32_t>::max()),
        makeIntegerPaletteParameter("cycle_step", "Cycle Step", render::EffectParameterControlType::Slider, 8, 0, 255),
    };
}

[[nodiscard]] bool registerBuiltInPalettes(PaletteCatalogStore& paletteCatalogStore)
{
    return paletteCatalogStore.registerPalette("lw.random-cycle", "Random Cycle", makeRandomCyclePaletteParameters(),
                                               makeRandomCyclePaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.random-smooth", "Random Smooth", makeRandomSmoothPaletteParameters(),
                                               makeRandomSmoothPaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.rainbow", "Rainbow", makeRainbowPaletteParameters(),
                                               makeRainbowPaletteFactory()) &&
           paletteCatalogStore.registerPalette("lw.temporal-rainbow", "Temporal Rainbow",
                                               makeTemporalRainbowPaletteParameters(),
                                               makeTemporalRainbowPaletteFactory());
}

} // namespace

OutputsModule::OutputsModule() : Module(ModuleName, true)
{
    descriptors_ = std::vector<std::unique_ptr<OutputTypeDescriptor>>();
    descriptors_.push_back(std::make_unique<DebugOnlyOutputTypeDescriptor>());

#if LUMALINK_PLATFORM_ARDUINO

    descriptors_.push_back(std::make_unique<DotStarOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Lpd8806OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Lpd6803OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Ws2801OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<P9813OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<PwmLightOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Ws2812xOutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Tm1829OutputTypeDescriptor>());
    descriptors_.push_back(std::make_unique<Tm1814OutputTypeDescriptor>());
#endif
}

OutputsModule::~OutputsModule() = default;

bool OutputsModule::initialize(ServiceRegistry& services)
{
    if (registered_)
    {
        return true;
    }

    OutputFactory* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (outputFactory == nullptr)
    {
        return false;
    }

    registered_ = true;
    for (const auto& descriptor : descriptors_)
    {
        registered_ = outputFactory->registerOutputType(*descriptor) && registered_;
    }

    if (PaletteCatalogStore* paletteCatalogStore =
            services.find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);
        paletteCatalogStore != nullptr)
    {
        registered_ = registerBuiltInPalettes(*paletteCatalogStore) && registered_;
    }

    return registered_;
}

bool OutputsModule::configure(ServiceRegistry& services)
{
    (void)services;
    return registered_;
}

} // namespace lumalink