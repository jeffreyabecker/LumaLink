#include "render/commands/RenderCommandApplyShared.h"

#include <vector>

#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"

namespace lumalink::render::commands
{

namespace
{

static constexpr std::string_view FallbackEffectId = EffectsCoreModule::DefaultEffectId;

bool rangesOverlap(const uint32_t firstStart, const uint32_t firstLength,
                   const uint32_t secondStart, const uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

std::string serializePaletteParameterValue(const JsonVariantConst value)
{
    if (value.is<bool>())
    {
        return value.as<bool>() ? "true" : "false";
    }

    if (value.is<const char*>())
    {
        return std::string(value.as<const char*>());
    }

    if (value.is<float>() || value.is<double>())
    {
        return std::to_string(value.as<double>());
    }

    if (value.is<int64_t>())
    {
        return std::to_string(value.as<int64_t>());
    }

    if (value.is<uint64_t>())
    {
        return std::to_string(value.as<uint64_t>());
    }

    return {};
}

} // namespace

std::string_view renderModeName(const SegmentRenderMode mode)
{
    switch (mode)
    {
        case SegmentRenderMode::Off:
            return "off";
        case SegmentRenderMode::Effect:
            return "effect";
        case SegmentRenderMode::External:
            return "external";
    }

    return "unknown";
}

std::string makeFullRangeStopPaletteSource(const std::string_view startColorHex,
                                           const std::string_view endColorHex)
{
    return "0," + std::string(startColorHex) + "|" +
           std::to_string(static_cast<unsigned long long>(PaletteDomainMaxIndex)) + "," + std::string(endColorHex);
}

bool hasOverlappingRunWithinSegment(const std::span<const SegmentRunConfig> existingRunsInSameSegment,
                                    const SegmentRunConfig& run)
{
    for (const SegmentRunConfig& existing : existingRunsInSameSegment)
    {
        if (existing.outputKey != run.outputKey)
        {
            continue;
        }

        if (rangesOverlap(existing.physicalStart, existing.physicalLength, run.physicalStart, run.physicalLength))
        {
            return true;
        }
    }

    return false;
}

RuntimePaletteHandle resolvePalette(RenderPipelineDependencies& dependencies, const std::string_view paletteSource)
{
    dependencies.logger.trace("Resolving palette for source '{}'", std::string(paletteSource));

    RuntimePaletteHandle palette = dependencies.paletteCatalogStore.createPalette(paletteSource);
    if (palette)
    {
        return palette;
    }

    dependencies.logger.trace("Palette not found in catalog; using fallback for {}", std::string(paletteSource));
    const std::string fallbackSource = makeFullRangeStopPaletteSource("000000", "FFFFFF");
    return RuntimePalette::parseDynamic(fallbackSource.c_str());
}

void applyPaletteParameters(RenderPipelineDependencies& dependencies, RuntimePaletteInterface* palette,
                            const JsonDocument& paletteParameters)
{
    const JsonObjectConst paletteParameterObject = paletteParameters.as<JsonObjectConst>();
    const std::size_t paletteParameterCount = paletteParameterObject.isNull() ? 0U : paletteParameterObject.size();

    if (palette == nullptr || paletteParameterCount == 0U)
    {
        if (palette == nullptr && paletteParameterCount > 0U)
        {
            dependencies.logger.trace("Skipped palette parameter application because palette was null; params={}",
                                      paletteParameterCount);
        }
        return;
    }

    std::vector<std::string> valueTexts;
    valueTexts.reserve(paletteParameterCount);
    for (const JsonPairConst parameter : paletteParameterObject)
    {
        valueTexts.push_back(serializePaletteParameterValue(parameter.value()));
    }

    std::vector<RuntimePaletteInterface::SettingsEntry> settings;
    settings.reserve(paletteParameterCount);
    std::size_t index = 0;
    for (const JsonPairConst parameter : paletteParameterObject)
    {
        settings.emplace_back(parameter.key().c_str(), valueTexts[index].c_str());
        ++index;
    }

    palette->updateSettings(settings);
}

void applyEffectParameters(render::BaseEffect* effect, const JsonDocument& effectParameters)
{
    if (effect == nullptr)
    {
        return;
    }

    render::EffectRenderingContext context{};
    effect->setParameters(effectParameters.as<JsonVariantConst>(), context);
}

render::BaseEffectPtr resolveEffect(RenderPipelineDependencies& dependencies, const std::string_view effectId)
{
    if (effectId.empty() || effectId == FallbackEffectId)
    {
        return std::make_unique<effects::FillEffect>();
    }

    const render::EffectRegistration* registration = dependencies.effectManager.find(effectId);
    if (registration != nullptr)
    {
        render::BaseEffectPtr instance = registration->createInstance();
        if (instance != nullptr)
        {
            return instance;
        }
    }

    dependencies.logger.warn("No effect available for {}; using NilEffect", effectId);
    return std::make_unique<render::NilEffect>();
}

render::BaseEffectPtr makeEffectStageRuntime(RenderPipelineDependencies& dependencies,
                                             const ConfiguredRenderEffectStage& configuredStage)
{
    if (!configuredStage.enabled)
    {
        return nullptr;
    }

    render::BaseEffectPtr instance = resolveEffect(dependencies, configuredStage.requestedEffectId);
    if (instance == nullptr)
    {
        dependencies.logger.trace("Effect stage runtime creation returned null: effectId={}",
                                  configuredStage.requestedEffectId);
        return nullptr;
    }

    applyEffectParameters(instance.get(), configuredStage.parameterValues);
    const JsonVariantConst effectParameters = configuredStage.parameterValues.as<JsonVariantConst>();
    dependencies.logger.trace("Built effect stage runtime: effectId={} enabled={} params={}",
                              configuredStage.requestedEffectId, configuredStage.enabled,
                              effectParameters.is<JsonObjectConst>() ? effectParameters.as<JsonObjectConst>().size()
                                                                      : 0U);
    return instance;
}

void resetSegmentRuntime(RenderSegmentState& runtimeSegment)
{
    runtimeSegment.renderedFrames = 0;
    runtimeSegment.nextEligibleFrameIndex = 0;
    runtimeSegment.offPixelsCleared = false;

    for (auto& effectStage : runtimeSegment.effectStages)
    {
        if (effectStage != nullptr)
        {
            effectStage->resetRuntimeState();
        }
    }
}

} // namespace lumalink::render::commands
