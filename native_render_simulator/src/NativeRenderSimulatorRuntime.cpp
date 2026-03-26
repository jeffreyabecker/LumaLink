#include <utility>

namespace PicoLED::NativeRenderSimulator::Detail
{

[[nodiscard]] RuntimePaletteHandle resolvePalette(const PaletteCatalogStore& paletteCatalogStore,
                                                  const std::string_view paletteSource, std::string& errorMessage)
{
    if (!paletteSource.empty() && !paletteSourceLooksLikeStops(paletteSource) &&
        paletteCatalogStore.findPalette(paletteSource) == nullptr)
    {
        errorMessage = "Unknown palette source: " + std::string(paletteSource);
        return nullptr;
    }

    RuntimePaletteHandle palette = paletteCatalogStore.createPalette(paletteSource);
    if (palette == nullptr)
    {
        errorMessage = "Failed to create palette runtime";
    }

    return palette;
}

[[nodiscard]] std::span<const Render::EffectParameterDescriptor>
paletteParameterDescriptors(const PaletteCatalogStore& paletteCatalogStore, const std::string_view paletteSource)
{
    if (paletteSource.empty() || paletteSourceLooksLikeStops(paletteSource))
    {
        return {};
    }

    const PaletteCatalogEntry* entry = paletteCatalogStore.findPalette(paletteSource);
    if (entry == nullptr)
    {
        return {};
    }

    return std::span<const Render::EffectParameterDescriptor>(entry->parameters.data(), entry->parameters.size());
}

[[nodiscard]] std::string serializeParameterValue(const Render::EffectParameterValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        return std::to_string(std::get<int32_t>(value));
    }

    if (std::holds_alternative<float>(value))
    {
        return std::to_string(std::get<float>(value));
    }

    if (std::holds_alternative<bool>(value))
    {
        return std::get<bool>(value) ? "true" : "false";
    }

    return std::get<std::string>(value);
}

void applyPaletteParameters(RuntimePaletteInterface& palette, const std::vector<RenderParameterSpec>& parameters)
{
    if (parameters.empty())
    {
        return;
    }

    std::vector<std::string> texts;
    texts.reserve(parameters.size());
    for (const RenderParameterSpec& parameter : parameters)
    {
        texts.push_back(serializeParameterValue(parameter.value));
    }

    std::vector<RuntimePaletteInterface::SettingsEntry> settings;
    settings.reserve(parameters.size());
    for (std::size_t index = 0; index < parameters.size(); ++index)
    {
        settings.emplace_back(parameters[index].id.c_str(), texts[index].c_str());
    }

    palette.updateSettings(settings);
}

[[nodiscard]] const Render::EffectRegistration* resolveEffectRegistration(const EffectManager& effectManager,
                                                                          const std::string_view effectId,
                                                                          std::string& errorMessage)
{
    const std::string_view resolvedId = effectId.empty() ? EffectsCoreModule::DefaultEffectId : effectId;
    const Render::EffectRegistration* registration = effectManager.find(resolvedId);
    if (registration == nullptr)
    {
        errorMessage = "Unknown effect id: " + std::string(resolvedId);
        return nullptr;
    }

    return registration;
}

[[nodiscard]] Render::BaseEffectPtr buildEffectRuntime(const EffectManager& effectManager, const EffectStageSpec& spec,
                                                       std::string& errorMessage)
{
    if (!spec.enabled)
    {
        return nullptr;
    }

    const Render::EffectRegistration* registration = resolveEffectRegistration(effectManager, spec.id, errorMessage);
    if (registration == nullptr)
    {
        return nullptr;
    }

    Render::BaseEffectPtr effect = registration->createInstance();
    if (effect == nullptr)
    {
        errorMessage = "Failed to create effect runtime for id: " + std::string(registration->id);
        return nullptr;
    }

    if (!spec.parameters.empty())
    {
        std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
        parameters.reserve(spec.parameters.size());
        for (const RenderParameterSpec& parameter : spec.parameters)
        {
            parameters.emplace_back(parameter.id, parameter.value);
        }

        Render::EffectRenderingContext context{};
        effect->setParameters(parameters, context);
    }

    return effect;
}

[[nodiscard]] bool simulate(const SimulationConfig& config, const OutputEncoding& outputEncoding,
                            const PaletteCatalogStore& paletteCatalogStore, const EffectManager& effectManager,
                            SimulationResult& result, std::string& errorMessage)
{
    PixelSurface surface(config.pixelCount);

    RenderSegmentState segment;
    segment.segmentKey = "native-simulator";
    segment.renderMode = SegmentRenderMode::Effect;
    segment.pixels = surface.view();

    segment.palette = resolvePalette(paletteCatalogStore, config.palette.source, errorMessage);
    if (segment.palette == nullptr)
    {
        return false;
    }
    applyPaletteParameters(*segment.palette, config.palette.parameters);

    if (config.effects.empty())
    {
        const EffectStageSpec defaultStage;
        Render::BaseEffectPtr effect = buildEffectRuntime(effectManager, defaultStage, errorMessage);
        if (effect == nullptr)
        {
            return false;
        }

        segment.effectStages.push_back(std::move(effect));
    }
    else
    {
        segment.effectStages.reserve(config.effects.size());
        for (const EffectStageSpec& effectSpec : config.effects)
        {
            Render::BaseEffectPtr effect = buildEffectRuntime(effectManager, effectSpec, errorMessage);
            if (effectSpec.enabled && effect == nullptr)
            {
                return false;
            }

            segment.effectStages.push_back(std::move(effect));
        }
    }

    uint32_t tick = 0;
    while (tick < config.durationTicks)
    {
        const RenderSegmentState::FrameRenderResult frameResult = segment.renderDueFrame(tick);
        if (frameResult.rendered)
        {
            result.rows.push_back(SimulationRow{
                .tickIndex = tick,
                .pixelBytes = encodePixels(segment.pixels, outputEncoding),
            });
        }

        if (segment.nextEligibleFrameIndex != 0U && segment.nextEligibleFrameIndex > tick)
        {
            tick = segment.nextEligibleFrameIndex;
            continue;
        }

        ++tick;
    }

    return true;
}

} // namespace PicoLED::NativeRenderSimulator::Detail