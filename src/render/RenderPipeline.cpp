#include "render/RenderPipeline.h"

#include <algorithm>
#include <functional>
#include <type_traits>
#include <utility>

#include "kernel/PaletteCatalogStore.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "render/FillEffect.h"
#include "render/OutputFactory.h"
#include "render/PaletteDefinitions.h"

namespace PicoLED
{

namespace
{

static constexpr std::string_view FallbackEffectId = EffectsCoreModule::DefaultEffectId;

[[nodiscard]] bool rangesOverlap(uint32_t firstStart, uint32_t firstLength, uint32_t secondStart, uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

[[nodiscard]] bool hasOverlappingRun(std::span<const SegmentRunConfig> existingRuns, const SegmentRunConfig& run)
{
    for (const SegmentRunConfig& existing : existingRuns)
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

void bumpSegmentVersion(RenderSegmentState& runtimeSegment)
{
    ++runtimeSegment.appliedStateVersion;
}

[[nodiscard]] std::string serializePaletteParameterValue(const RenderEffectParameterValue& value)
{
    return std::visit(
        [](const auto& concreteValue) -> std::string
        {
            using TValue = std::decay_t<decltype(concreteValue)>;

            if constexpr (std::is_same_v<TValue, bool>)
            {
                return concreteValue ? "true" : "false";
            }
            else if constexpr (std::is_same_v<TValue, std::string>)
            {
                return concreteValue;
            }
            else
            {
                return std::to_string(concreteValue);
            }
        },
        value);
}

} // namespace

RenderPipeline::RenderPipeline(IRenderCommandQueue& renderCommandQueue, const EffectManager* effectManager,
                               const PaletteCatalogStore* paletteCatalogStore)
    : renderCommandQueue_(renderCommandQueue), effectManager_(effectManager), paletteCatalogStore_(paletteCatalogStore)
{
}

const std::map<std::string, RenderSegmentState>& RenderPipeline::runtimeSegments() const
{
    return runtimeSegments_;
}

bool RenderPipeline::adoptOutputBus(std::string key, std::unique_ptr<lw::IPixelBus<Color>> bus)
{
    if (key.empty() || bus == nullptr)
    {
        return false;
    }

    OutputRuntimeState runtimeOutput;
    runtimeOutput.key = key;
    runtimeOutput.bus = std::move(bus);
    outputs_[runtimeOutput.key] = std::move(runtimeOutput);

    const auto outputIterator = outputs_.find(key);
    if (outputIterator == outputs_.end())
    {
        return false;
    }

    std::vector<std::string> invalidSegments;
    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        const bool referencesOutput =
            std::any_of(runtimeSegment.outputKeys.begin(), runtimeSegment.outputKeys.end(),
                        [&key](const std::string_view currentKey) { return currentKey == key; });
        if (!referencesOutput)
        {
            continue;
        }

        if (runtimeSegment.outputKeys.size() == 1U && runtimeSegment.outputKeys.front() == runtimeSegment.segmentKey &&
            runtimeSegment.segmentKey == key)
        {
            runtimeSegment.outputKeys = std::vector<std::string_view>{outputIterator->first};
            runtimeSegment.pixels = outputIterator->second.bus->pixels();
            continue;
        }

        invalidSegments.push_back(runtimeSegment.segmentKey);
    }

    for (const std::string& segmentKey : invalidSegments)
    {
        runtimeSegments_.erase(segmentKey);
    }

    return true;
}

lw::IPixelBus<Color>* RenderPipeline::findOutputBus(const std::string_view key)
{
    const auto iterator = outputs_.find(std::string(key));
    if (iterator == outputs_.end())
    {
        return nullptr;
    }

    return iterator->second.bus.get();
}

const lw::IPixelBus<Color>* RenderPipeline::findOutputBus(const std::string_view key) const
{
    const auto iterator = outputs_.find(std::string(key));
    if (iterator == outputs_.end())
    {
        return nullptr;
    }

    return iterator->second.bus.get();
}

RenderSegmentState* RenderPipeline::findRuntimeSegment(const std::string_view key)
{
    const auto iterator = runtimeSegments_.find(std::string(key));
    if (iterator == runtimeSegments_.end())
    {
        return nullptr;
    }

    return &iterator->second;
}

const RenderSegmentState* RenderPipeline::findRuntimeSegment(const std::string_view key) const
{
    const auto iterator = runtimeSegments_.find(std::string(key));
    if (iterator == runtimeSegments_.end())
    {
        return nullptr;
    }

    return &iterator->second;
}

RuntimePaletteHandle RenderPipeline::resolvePalette(const std::string_view paletteSource) const
{
    RuntimePaletteHandle palette =
        paletteCatalogStore_ != nullptr ? paletteCatalogStore_->createPalette(paletteSource) : RuntimePaletteHandle{};
    if (palette)
    {
        return palette;
    }

    const std::string fallbackPaletteSource = makeFullRangeStopPaletteSource("000000", "FFFFFF");
    if (paletteCatalogStore_ != nullptr)
    {
        return paletteCatalogStore_->createPalette(fallbackPaletteSource);
    }

    return ::lw::colors::palettes::Palette<Color>::parseDynamic(fallbackPaletteSource.c_str());
}

Render::BaseEffectPtr RenderPipeline::resolveEffect(const std::string_view effectId) const
{
    if (effectManager_ != nullptr && !effectId.empty())
    {
        const Render::EffectRegistration* registration = effectManager_->find(effectId);
        if (registration != nullptr)
        {
            Render::BaseEffectPtr instance = registration->createInstance();
            if (instance != nullptr)
            {
                return instance;
            }
        }
    }

    if (effectManager_ != nullptr)
    {
        const Render::EffectRegistration* fallbackRegistration = effectManager_->find(FallbackEffectId);
        if (fallbackRegistration != nullptr)
        {
            Render::BaseEffectPtr instance = fallbackRegistration->createInstance();
            if (instance != nullptr)
            {
                return instance;
            }
        }
    }

    return std::make_unique<Render::FillEffect>();
}

Render::BaseEffectPtr RenderPipeline::resolveFilter(const std::string_view effectId) const
{
    if (effectManager_ == nullptr || effectId.empty())
    {
        return nullptr;
    }

    const Render::EffectRegistration* registration = effectManager_->find(effectId);
    if (registration == nullptr)
    {
        return nullptr;
    }

    return registration->createInstance();
}

void RenderPipeline::buildEffectStages(RenderSegmentState& runtimeSegment,
                                       const std::span<const ConfiguredRenderEffectStage> configuredStages) const
{
    runtimeSegment.effectStages.clear();
    runtimeSegment.effectStages.reserve(configuredStages.size() + 1U);

    bool foundSource = false;

    for (const ConfiguredRenderEffectStage& configuredStage : configuredStages)
    {
        if (!configuredStage.enabled)
        {
            continue;
        }

        RenderEffectStageKind stageKind = RenderEffectStageKind::Source;
        const Render::EffectRegistration* registration =
            effectManager_ != nullptr ? effectManager_->find(configuredStage.requestedEffectId) : nullptr;
        if (registration != nullptr)
        {
            stageKind = registration->stageKind == Render::EffectStageKind::Filter ? RenderEffectStageKind::Filter
                                                                                   : RenderEffectStageKind::Source;
        }
        else if (foundSource)
        {
            continue;
        }

        Render::BaseEffectPtr instance = stageKind == RenderEffectStageKind::Source
                                             ? resolveEffect(configuredStage.requestedEffectId)
                                             : resolveFilter(configuredStage.requestedEffectId);
        if (instance == nullptr)
        {
            continue;
        }

        applyEffectParameters(instance.get(), configuredStage.parameterValues);

        RenderSegmentState::EffectStageRuntime stageRuntime;
        stageRuntime.requestedEffectId = configuredStage.requestedEffectId;
        stageRuntime.stageKind = stageKind;
        stageRuntime.instance = std::move(instance);
        runtimeSegment.effectStages.push_back(std::move(stageRuntime));

        if (stageKind == RenderEffectStageKind::Source)
        {
            foundSource = true;
        }
    }

    if (!foundSource)
    {
        RenderSegmentState::EffectStageRuntime fallbackStage;
        fallbackStage.stageKind = RenderEffectStageKind::Source;
        fallbackStage.instance = resolveEffect({});
        runtimeSegment.effectStages.insert(runtimeSegment.effectStages.begin(), std::move(fallbackStage));
    }
}

void RenderPipeline::applyEffectParameters(Render::BaseEffect* effect,
                                           const std::span<const RenderEffectParameterDto> effectParameters) const
{
    if (effect == nullptr)
    {
        return;
    }

    std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
    parameters.reserve(effectParameters.size());
    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        parameters.emplace_back(parameter.id, parameter.value);
    }

    effect->setParameters(parameters);
}

void RenderPipeline::applyPaletteParameters(RuntimePaletteInterface* palette,
                                            const std::span<const RenderPaletteParameterDto> paletteParameters) const
{
    if (palette == nullptr || paletteParameters.empty())
    {
        return;
    }

    std::vector<std::string> valueTexts;
    valueTexts.reserve(paletteParameters.size());
    for (const RenderPaletteParameterDto& parameter : paletteParameters)
    {
        valueTexts.push_back(serializePaletteParameterValue(parameter.value));
    }

    std::vector<RuntimePaletteInterface::SettingsEntry> settings;
    settings.reserve(paletteParameters.size());
    for (std::size_t index = 0; index < paletteParameters.size(); ++index)
    {
        settings.emplace_back(paletteParameters[index].id.c_str(), valueTexts[index].c_str());
    }

    palette->updateSettings(settings);
}

void RenderPipeline::resetSegmentRuntime(RenderSegmentState& runtimeSegment) const
{
    runtimeSegment.renderedFrames = 0;
    runtimeSegment.nextFrameDueAtMs = 0;
    runtimeSegment.offPixelsCleared = false;
    for (auto& effectStage : runtimeSegment.effectStages)
    {
        if (effectStage.instance != nullptr)
        {
            effectStage.instance->resetRuntimeState();
        }
    }

    bumpSegmentVersion(runtimeSegment);
}

bool RenderPipeline::resolveSegmentPixels(RenderSegmentState& runtimeSegment,
                                          const std::optional<SegmentDefinitionConfig>& segmentDefinition)
{
    std::vector<std::string_view> outputKeys;
    std::vector<PixelView> slices;

    if (segmentDefinition.has_value() && !segmentDefinition->runs.empty())
    {
        outputKeys.reserve(segmentDefinition->runs.size());
        slices.reserve(segmentDefinition->runs.size());

        for (std::size_t index = 0; index < segmentDefinition->runs.size(); ++index)
        {
            const SegmentRunConfig& run = segmentDefinition->runs[index];
            if (run.outputKey.empty() || run.physicalLength == 0 ||
                hasOverlappingRun(std::span<const SegmentRunConfig>{segmentDefinition->runs.data(), index}, run))
            {
                return false;
            }

            auto outputIterator = outputs_.find(run.outputKey);
            if (outputIterator == outputs_.end() || outputIterator->second.bus == nullptr)
            {
                return false;
            }

            PixelView& pixels = outputIterator->second.bus->pixels();
            const uint64_t physicalEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
            if (physicalEnd > pixels.size())
            {
                return false;
            }

            outputKeys.push_back(outputIterator->first);
            slices.push_back(pixels.slice(run.physicalStart, run.physicalStart + run.physicalLength));
        }
    }
    else
    {
        auto outputIterator = outputs_.find(runtimeSegment.segmentKey);
        if (outputIterator == outputs_.end() || outputIterator->second.bus == nullptr)
        {
            return false;
        }

        outputKeys.push_back(outputIterator->first);
        slices.push_back(outputIterator->second.bus->pixels());
    }

    runtimeSegment.outputKeys = std::move(outputKeys);
    if (slices.empty())
    {
        runtimeSegment.pixels = PixelView{};
        return false;
    }

    if (slices.size() == 1U)
    {
        runtimeSegment.pixels = slices.front();
        return true;
    }

    std::vector<std::reference_wrapper<PixelView>> sliceReferences;
    sliceReferences.reserve(slices.size());
    for (PixelView& slice : slices)
    {
        sliceReferences.emplace_back(slice);
    }

    runtimeSegment.pixels = PixelView::concatenate(
        std::span<const std::reference_wrapper<PixelView>>{sliceReferences.data(), sliceReferences.size()});
    return true;
}

bool RenderPipeline::upsertRuntimeSegment(const ConfiguredRenderSegmentState& configuredSegment,
                                          const std::optional<SegmentDefinitionConfig>& segmentDefinition)
{
    if (configuredSegment.segmentKey.empty())
    {
        return false;
    }

    RenderSegmentState runtimeSegment;
    runtimeSegment.segmentKey = configuredSegment.segmentKey;
    runtimeSegment.renderMode = configuredSegment.renderMode;
    runtimeSegment.palette = resolvePalette(configuredSegment.paletteSource);
    applyPaletteParameters(runtimeSegment.palette.get(), configuredSegment.paletteParameters);
    runtimeSegment.configuredEffectStages = configuredSegment.effectStages;
    buildEffectStages(runtimeSegment, runtimeSegment.configuredEffectStages);

    if (!resolveSegmentPixels(runtimeSegment, segmentDefinition))
    {
        return false;
    }

    resetSegmentRuntime(runtimeSegment);
    runtimeSegments_[runtimeSegment.segmentKey] = std::move(runtimeSegment);
    return true;
}

bool RenderPipeline::addOrUpdateOutput(const AddOutputRenderCommand& command)
{
    const std::string_view key = command.outputDescriptor.key;
    if (key.empty())
    {
        return false;
    }

    std::unique_ptr<lw::IPixelBus<Color>> bus = OutputFactory::buildBus(command.outputDescriptor);
    if (bus == nullptr)
    {
        return false;
    }

    return adoptOutputBus(std::string(key), std::move(bus));
}

bool RenderPipeline::deleteOutput(const DeleteOutputRenderCommand& command)
{
    outputs_.erase(command.outputKey);

    std::vector<std::string> invalidSegments;
    for (const auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        const bool referencesOutput =
            std::any_of(runtimeSegment.outputKeys.begin(), runtimeSegment.outputKeys.end(),
                        [&command](const std::string_view currentKey) { return currentKey == command.outputKey; });
        if (referencesOutput)
        {
            invalidSegments.push_back(segmentKey);
        }
    }

    for (const std::string& segmentKey : invalidSegments)
    {
        runtimeSegments_.erase(segmentKey);
    }

    return true;
}

bool RenderPipeline::addOrUpdateSegment(const AddSegmentRenderCommand& command)
{
    return upsertRuntimeSegment(command.configuredSegment, command.segmentDefinition);
}

bool RenderPipeline::deleteSegment(const DeleteSegmentRenderCommand& command)
{
    return runtimeSegments_.erase(command.segmentKey) != 0U;
}

bool RenderPipeline::setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    runtimeSegment->renderMode = command.renderMode;
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::setSegmentPalette(const SetSegmentPaletteRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    runtimeSegment->palette = resolvePalette(command.paletteSource);
    applyPaletteParameters(runtimeSegment->palette.get(), command.paletteParameters);
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::setSegmentEffectStage(const SetSegmentEffectStageRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    while (runtimeSegment->configuredEffectStages.size() <= command.stageIndex)
    {
        runtimeSegment->configuredEffectStages.push_back(makeConfiguredRenderEffectStage({}, {}, false));
    }

    runtimeSegment->configuredEffectStages[command.stageIndex] = command.effectStage;
    buildEffectStages(*runtimeSegment, runtimeSegment->configuredEffectStages);
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::deleteSegmentEffectStage(const DeleteSegmentEffectStageRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr || command.stageIndex >= runtimeSegment->configuredEffectStages.size())
    {
        return false;
    }

    runtimeSegment->configuredEffectStages.erase(
        runtimeSegment->configuredEffectStages.begin() + static_cast<std::ptrdiff_t>(command.stageIndex));
    buildEffectStages(*runtimeSegment, runtimeSegment->configuredEffectStages);
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::setSegmentDisplay(const SetSegmentDisplayRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    if (runtimeSegment->renderMode != SegmentRenderMode::External || runtimeSegment->pixels.size() == 0U)
    {
        return true;
    }

    copyDisplayBufferToPixels(command.colors, runtimeSegment->pixels);
    runtimeSegment->offPixelsCleared = false;
    bumpSegmentVersion(*runtimeSegment);
    pendingOutputShow_ = true;
    return true;
}

bool RenderPipeline::syncPaletteStates()
{
    std::map<uint32_t, std::vector<RuntimePaletteInterface*>> palettesByTypeCode;

    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        if (!runtimeSegment.palette)
        {
            continue;
        }

        palettesByTypeCode[runtimeSegment.palette->typeCode()].push_back(runtimeSegment.palette.get());
    }

    for (auto& [typeCode, paletteGroup] : palettesByTypeCode)
    {
        (void)typeCode;
        if (paletteGroup.size() <= 1U || paletteGroup.front() == nullptr)
        {
            continue;
        }

        RuntimePaletteInterface* sourcePalette = paletteGroup.front();
        for (std::size_t index = 1; index < paletteGroup.size(); ++index)
        {
            RuntimePaletteInterface* targetPalette = paletteGroup[index];
            if (targetPalette == nullptr || targetPalette == sourcePalette)
            {
                continue;
            }

            sourcePalette->syncTo(targetPalette);
        }
    }

    return true;
}

bool RenderPipeline::syncEffectStates()
{
    std::map<uint32_t, std::vector<Render::BaseEffect*>> effectsByTypeCode;

    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;
        for (auto& effectStage : runtimeSegment.effectStages)
        {
            if (effectStage.instance != nullptr)
            {
                effectsByTypeCode[effectStage.instance->typeCode()].push_back(effectStage.instance.get());
            }
        }
    }

    for (auto& [typeCode, effectGroup] : effectsByTypeCode)
    {
        (void)typeCode;
        if (effectGroup.size() <= 1U || effectGroup.front() == nullptr)
        {
            continue;
        }

        Render::BaseEffect* sourceEffect = effectGroup.front();
        for (std::size_t index = 1; index < effectGroup.size(); ++index)
        {
            Render::BaseEffect* targetEffect = effectGroup[index];
            if (targetEffect == nullptr || targetEffect == sourceEffect)
            {
                continue;
            }

            sourceEffect->syncTo(*targetEffect);
        }
    }

    return true;
}

bool RenderPipeline::drainCommandQueue()
{
    RenderCommandBatch commands;
    while (renderCommandQueue_.tryDequeue(commands))
    {
        for (RenderCommandPtr& command : commands)
        {
            if (command == nullptr || !applyCommand(*command))
            {
                return false;
            }

            command.reset();
        }

        commands.clear();
    }

    return true;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    switch (command.typeCode())
    {
        case RenderCommandType::AddOutput:
            return addOrUpdateOutput(static_cast<const AddOutputRenderCommand&>(command));

        case RenderCommandType::DeleteOutput:
            return deleteOutput(static_cast<const DeleteOutputRenderCommand&>(command));

        case RenderCommandType::AddSegment:
            return addOrUpdateSegment(static_cast<const AddSegmentRenderCommand&>(command));

        case RenderCommandType::DeleteSegment:
            return deleteSegment(static_cast<const DeleteSegmentRenderCommand&>(command));

        case RenderCommandType::SetSegmentRenderMode:
            return setSegmentRenderMode(static_cast<const SetSegmentRenderModeRenderCommand&>(command));

        case RenderCommandType::SetSegmentPalette:
            return setSegmentPalette(static_cast<const SetSegmentPaletteRenderCommand&>(command));

        case RenderCommandType::SetSegmentEffectStage:
            return setSegmentEffectStage(static_cast<const SetSegmentEffectStageRenderCommand&>(command));

        case RenderCommandType::DeleteSegmentEffectStage:
            return deleteSegmentEffectStage(static_cast<const DeleteSegmentEffectStageRenderCommand&>(command));

        case RenderCommandType::SetSegmentDisplay:
            return setSegmentDisplay(static_cast<const SetSegmentDisplayRenderCommand&>(command));

        case RenderCommandType::SyncPaletteStates:
            return syncPaletteStates();

        case RenderCommandType::SyncEffectStates:
            return syncEffectStates();
    }

    return false;
}

void RenderPipeline::clearPixels(PixelView& pixels) const
{
    for (std::size_t index = 0; index < pixels.size(); ++index)
    {
        pixels[index] = Color{};
    }
}

void RenderPipeline::copyDisplayBufferToPixels(const std::span<const Color> colors, PixelView& pixels) const
{
    const std::size_t copyCount = std::min(colors.size(), static_cast<std::size_t>(pixels.size()));
    for (std::size_t index = 0; index < copyCount; ++index)
    {
        pixels[index] = colors[index];
    }

    for (std::size_t index = copyCount; index < pixels.size(); ++index)
    {
        pixels[index] = Color{};
    }
}

bool RenderPipeline::showOutputs()
{
    bool showedAny = false;

    for (auto& [key, output] : outputs_)
    {
        (void)key;
        if (output.bus == nullptr)
        {
            output.busySkipCount = 0;
            continue;
        }

        if (!output.bus->isReadyToUpdate())
        {
            ++output.busySkipCount;
            continue;
        }

        output.bus->show();
        output.busySkipCount = 0;
        showedAny = true;
    }

    return showedAny;
}

bool RenderPipeline::renderDueFrame(const uint32_t nowMs)
{
    static constexpr uint32_t ResourceRetryDelayMs = 1;

    bool renderedAny = false;
    for (auto& [segmentKey, runtimeSegment] : runtimeSegments_)
    {
        (void)segmentKey;

        if (runtimeSegment.renderMode == SegmentRenderMode::Off)
        {
            runtimeSegment.nextFrameDueAtMs = 0;
            if (!runtimeSegment.offPixelsCleared && runtimeSegment.pixels.size() != 0U)
            {
                clearPixels(runtimeSegment.pixels);
                runtimeSegment.offPixelsCleared = true;
                pendingOutputShow_ = true;
                bumpSegmentVersion(runtimeSegment);
            }
            continue;
        }

        runtimeSegment.offPixelsCleared = false;

        if (runtimeSegment.renderMode == SegmentRenderMode::External)
        {
            runtimeSegment.nextFrameDueAtMs = 0;
            continue;
        }

        if (runtimeSegment.nextFrameDueAtMs != 0U && nowMs < runtimeSegment.nextFrameDueAtMs)
        {
            continue;
        }

        if (!runtimeSegment.palette || runtimeSegment.effectStages.empty() || runtimeSegment.pixels.size() == 0U)
        {
            runtimeSegment.nextFrameDueAtMs = nowMs + ResourceRetryDelayMs;
            continue;
        }

        const uint32_t frameNumber = runtimeSegment.renderedFrames;
        uint32_t nextFrameDelayMs = UINT32_MAX;
        bool renderedStage = false;
        for (auto& effectStage : runtimeSegment.effectStages)
        {
            if (effectStage.instance == nullptr)
            {
                continue;
            }

            nextFrameDelayMs =
                std::min(nextFrameDelayMs,
                         effectStage.instance->render(runtimeSegment.pixels, *runtimeSegment.palette, frameNumber));
            renderedStage = true;
        }

        if (!renderedStage)
        {
            runtimeSegment.nextFrameDueAtMs = nowMs + ResourceRetryDelayMs;
            continue;
        }

        ++runtimeSegment.renderedFrames;
        runtimeSegment.nextFrameDueAtMs = nowMs + std::max<uint32_t>(1U, nextFrameDelayMs);
        pendingOutputShow_ = true;
        renderedAny = true;
    }

    if (!renderedAny && !pendingOutputShow_)
    {
        return false;
    }

    (void)showOutputs();
    pendingOutputShow_ = false;
    return renderedAny || !outputs_.empty();
}

bool RenderPipeline::loop(const uint32_t nowMs)
{
    if (!drainCommandQueue())
    {
        return false;
    }

    if (outputs_.empty() || runtimeSegments_.empty())
    {
        return false;
    }

    return renderDueFrame(nowMs);
}

} // namespace PicoLED