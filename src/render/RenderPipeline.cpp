#include "render/RenderPipeline.h"

#include <algorithm>
#include <format>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

#include "LumaLinkConfig.h"

#include "modules/effects_core/firmware/EffectsCoreModule.h"
#include "modules/effects_core/firmware/effects/FillEffect.h"
#include "render/OutputFactory.h"

namespace lumalink
{

namespace
{

static constexpr std::string_view FallbackEffectId = EffectsCoreModule::DefaultEffectId;

std::string_view renderCommandTypeName(const RenderCommandType type)
{
    switch (type)
    {
        case RenderCommandType::AddOutput:
            return "AddOutput";
        case RenderCommandType::DeleteOutput:
            return "DeleteOutput";
        case RenderCommandType::AddSegment:
            return "AddSegment";
        case RenderCommandType::DeleteSegment:
            return "DeleteSegment";
        case RenderCommandType::SetGlobalLightState:
            return "SetGlobalLightState";
        case RenderCommandType::SetGlobalBrightness:
            return "SetGlobalBrightness";
        case RenderCommandType::SetSegmentEnabled:
            return "SetSegmentEnabled";
        case RenderCommandType::SetSegmentRenderMode:
            return "SetSegmentRenderMode";
        case RenderCommandType::SetSegmentPalette:
            return "SetSegmentPalette";
        case RenderCommandType::SetSegmentEffectStage:
            return "SetSegmentEffectStage";
        case RenderCommandType::DeleteSegmentEffectStage:
            return "DeleteSegmentEffectStage";
        case RenderCommandType::SetSegmentDisplay:
            return "SetSegmentDisplay";
    }

    return "Unknown";
}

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

 bool rangesOverlap(uint32_t firstStart, uint32_t firstLength, uint32_t secondStart, uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

 bool hasOverlappingRunWithinSegment(std::span<const SegmentRunConfig> existingRunsInSameSegment,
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

 std::string serializePaletteParameterValue(const RenderEffectParameterValue& value)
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

RenderPipeline::RenderPipeline(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue, ICreateOutputBusses& outputFactory,
                               const IFindEffectRegistrations* effectManager,
                               const ICreatePalettes* paletteCatalogStore,
                               Logger* logger)
    : renderCommandQueue_(renderCommandQueue), outputFactory_(outputFactory), effectManager_(effectManager),
      paletteCatalogStore_(paletteCatalogStore), logger_(logger),
      commandQueueDrainer_(renderCommandQueue_, [this](const RenderCommand& command) { return applyCommand(command); }),
      frameRenderer_(
          runtimeSegments_, pendingOutputShow_, [this]() { return showOutputs(); },
          [this]() { return !outputs_.empty(); }, logger_)
{
}

void RenderPipeline::bindEffectManager(const IFindEffectRegistrations* effectManager)
{
    effectManager_ = effectManager;
}

void RenderPipeline::bindPaletteCatalog(const ICreatePalettes* paletteCatalogStore)
{
    paletteCatalogStore_ = paletteCatalogStore;
}

bool RenderPipeline::registerPostRenderCallback(std::string ownerKey, PostRenderCallback callback)
{
    if (ownerKey.empty() || !callback)
    {
        return false;
    }

    const auto existing = std::find_if(postRenderCallbacks_.begin(), postRenderCallbacks_.end(),
                                       [&ownerKey](const PostRenderCallbackRegistration& registration)
                                       { return registration.ownerKey == ownerKey; });
    if (existing != postRenderCallbacks_.end())
    {
        return false;
    }

    postRenderCallbacks_.push_back(PostRenderCallbackRegistration{std::move(ownerKey), std::move(callback)});
    return true;
}

const std::map<std::string, RenderSegmentState>& RenderPipeline::runtimeSegments() const
{
    return runtimeSegments_;
}

bool RenderPipeline::adoptOutputBus(std::string key, std::unique_ptr<lw::IPixelBus<lw::Color>> bus)
{
    if (key.empty() || bus == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Rejecting render output adoption: keyEmpty={} hasBus={}", key.empty(), bus != nullptr);
        }
        return false;
    }

    const bool replacingExisting = outputs_.find(key) != outputs_.end();

    OutputRuntimeState runtimeOutput;
    runtimeOutput.bus = std::move(bus);
    outputs_[key] = std::move(runtimeOutput);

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

    if (logger_ != nullptr)
    {
        logger_->info("{} render output: {}", replacingExisting ? "Replaced" : "Adopted", std::string(key));
        logger_->trace("Render output {} now bound; outputs={} invalidatedSegments={}", std::string(key),
                       outputs_.size(), invalidSegments.size());
    }

    return true;
}

const lw::IPixelBus<lw::Color>* RenderPipeline::findOutputBus(const std::string_view key) const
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

RuntimePaletteHandle RenderPipeline::resolvePalette(const std::string_view paletteSource) const
{
    RuntimePaletteHandle palette =
        paletteCatalogStore_ != nullptr ? paletteCatalogStore_->createPalette(paletteSource) : RuntimePaletteHandle{};
    if (palette)
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Resolved palette source: {}", std::string(paletteSource));
        }
        return palette;
    }

    const std::string fallbackPaletteSource = makeFullRangeStopPaletteSource("000000", "FFFFFF");
    if (paletteCatalogStore_ != nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Palette source fell back to default stops: requested={}", std::string(paletteSource));
        }
        return paletteCatalogStore_->createPalette(fallbackPaletteSource);
    }

    if (logger_ != nullptr)
    {
        logger_->trace("Palette catalog unavailable; parsing fallback stops palette for {}", std::string(paletteSource));
    }
    return ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(fallbackPaletteSource.c_str());
}

render::BaseEffectPtr RenderPipeline::resolveEffect(const std::string_view effectId) const
{
    if (effectManager_ != nullptr && !effectId.empty())
    {
        const render::EffectRegistration* registration = effectManager_->find(effectId);
        if (registration != nullptr)
        {
            render::BaseEffectPtr instance = registration->createInstance();
            if (instance != nullptr)
            {
                return instance;
            }
        }
        if (logger_ != nullptr)
        {
            logger_->warn("Effect not found, using fallback: {}", effectId);
        }
    }

    if (effectManager_ != nullptr)
    {
        const render::EffectRegistration* fallbackRegistration = effectManager_->find(FallbackEffectId);
        if (fallbackRegistration != nullptr)
        {
            render::BaseEffectPtr instance = fallbackRegistration->createInstance();
            if (instance != nullptr)
            {
                return instance;
            }
        }
    }

    if (logger_ != nullptr)
    {
        logger_->warn("No effect manager or fallback effect available, using FillEffect");
    }
    return std::make_unique<render::FillEffect>();
}

render::BaseEffectPtr RenderPipeline::makeEffectStageRuntime(const ConfiguredRenderEffectStage& configuredStage) const
{
    if (!configuredStage.enabled)
    {
        return nullptr;
    }

    render::BaseEffectPtr instance = resolveEffect(configuredStage.requestedEffectId);
    if (instance == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Effect stage runtime creation returned null: effectId={}", configuredStage.requestedEffectId);
        }
        return nullptr;
    }

    applyEffectParameters(instance.get(), configuredStage.parameterValues);
    if (logger_ != nullptr)
    {
        logger_->trace("Built effect stage runtime: effectId={} enabled={} params={}",
                       configuredStage.requestedEffectId, configuredStage.enabled,
                       configuredStage.parameterValues.size());
    }
    return instance;
}

void RenderPipeline::buildEffectStages(RenderSegmentState& runtimeSegment,
                                       const std::span<const ConfiguredRenderEffectStage> configuredStages) const
{
    runtimeSegment.effectStages.clear();
    runtimeSegment.effectStages.reserve(configuredStages.size());

    if (configuredStages.empty())
    {
        runtimeSegment.effectStages.push_back(makeEffectStageRuntime(makeConfiguredRenderEffectStage()));
        if (logger_ != nullptr)
        {
            logger_->trace("Segment {} had no configured stages; inserted default stage", runtimeSegment.segmentKey);
        }
        return;
    }

    for (const ConfiguredRenderEffectStage& configuredStage : configuredStages)
    {
        runtimeSegment.effectStages.push_back(makeEffectStageRuntime(configuredStage));
    }
}

void RenderPipeline::applyEffectParameters(render::BaseEffect* effect,
                                           const std::span<const RenderEffectParameterDto> effectParameters) const
{
    if (effect == nullptr)
    {
        return;
    }

    std::vector<std::pair<std::string_view, render::EffectParameterValue>> parameters;
    parameters.reserve(effectParameters.size());
    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        parameters.emplace_back(parameter.id, parameter.value);
    }

    render::EffectRenderingContext context{};
    effect->setParameters(parameters, context);
}

void RenderPipeline::applyPaletteParameters(RuntimePaletteInterface* palette,
                                            const std::span<const RenderPaletteParameterDto> paletteParameters) const
{
    if (palette == nullptr || paletteParameters.empty())
    {
        if (logger_ != nullptr && palette == nullptr && !paletteParameters.empty())
        {
            logger_->trace("Skipped palette parameter application because palette was null; params={}",
                           paletteParameters.size());
        }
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

bool RenderPipeline::resolveSegmentPixels(RenderSegmentState& runtimeSegment,
                                          const std::optional<SegmentDefinitionConfig>& segmentDefinition)
{
    std::vector<std::string_view> outputKeys;
    std::vector<lw::PixelView<lw::Color>> slices;

    if (segmentDefinition.has_value() && !segmentDefinition->runs.empty())
    {
        outputKeys.reserve(segmentDefinition->runs.size());
        slices.reserve(segmentDefinition->runs.size());

        for (std::size_t index = 0; index < segmentDefinition->runs.size(); ++index)
        {
            const SegmentRunConfig& run = segmentDefinition->runs[index];
            if (run.outputKey.empty() || run.physicalLength == 0 ||
                hasOverlappingRunWithinSegment(std::span<const SegmentRunConfig>{segmentDefinition->runs.data(), index},
                                               run))
            {
                if (logger_ != nullptr)
                {
                    logger_->trace("Segment {} run[{}] invalid: outputKey='{}' length={} overlapping={}",
                                   runtimeSegment.segmentKey, index, run.outputKey, run.physicalLength,
                                   hasOverlappingRunWithinSegment(
                                       std::span<const SegmentRunConfig>{segmentDefinition->runs.data(), index}, run));
                }
                return false;
            }

            auto outputIterator = outputs_.find(run.outputKey);
            if (outputIterator == outputs_.end() || outputIterator->second.bus == nullptr)
            {
                if (logger_ != nullptr)
                {
                    logger_->trace("Segment {} run[{}] could not bind output '{}'", runtimeSegment.segmentKey, index,
                                   run.outputKey);
                }
                return false;
            }

            lw::PixelView<lw::Color>& pixels = outputIterator->second.bus->pixels();
            const uint64_t physicalEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
            if (physicalEnd > pixels.size())
            {
                if (logger_ != nullptr)
                {
                    logger_->trace("Segment {} run[{}] out of range: start={} length={} outputPixels={}",
                                   runtimeSegment.segmentKey, index, run.physicalStart, run.physicalLength, pixels.size());
                }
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
            if (logger_ != nullptr)
            {
                logger_->trace("Segment {} could not bind implicit output with same key", runtimeSegment.segmentKey);
            }
            return false;
        }

        outputKeys.push_back(outputIterator->first);
        slices.push_back(outputIterator->second.bus->pixels());
    }

    runtimeSegment.outputKeys = std::move(outputKeys);
    if (slices.empty())
    {
        runtimeSegment.pixels = lw::PixelView<lw::Color>{};
        if (logger_ != nullptr)
        {
            logger_->trace("Segment {} resolved zero slices", runtimeSegment.segmentKey);
        }
        return false;
    }

    if (slices.size() == 1U)
    {
        runtimeSegment.pixels = slices.front();
        if (logger_ != nullptr)
        {
            logger_->trace("Segment {} bound single pixel slice with {} pixels", runtimeSegment.segmentKey,
                           runtimeSegment.pixels.size());
        }
        return true;
    }

    std::vector<std::reference_wrapper<lw::PixelView<lw::Color>>> sliceReferences;
    sliceReferences.reserve(slices.size());
    for (lw::PixelView<lw::Color>& slice : slices)
    {
        sliceReferences.emplace_back(slice);
    }

    runtimeSegment.pixels =
        lw::PixelView<lw::Color>::concatenate(std::span<const std::reference_wrapper<lw::PixelView<lw::Color>>>{
            sliceReferences.data(), sliceReferences.size()});
    if (logger_ != nullptr)
    {
        logger_->trace("Segment {} concatenated {} slices into {} pixels", runtimeSegment.segmentKey,
                       slices.size(), runtimeSegment.pixels.size());
    }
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
    runtimeSegment.enabled = configuredSegment.enabled;
    runtimeSegment.renderMode = configuredSegment.renderMode;
    runtimeSegment.palette = resolvePalette(configuredSegment.paletteSource);
    applyPaletteParameters(runtimeSegment.palette.get(), configuredSegment.paletteParameters);
    buildEffectStages(runtimeSegment, configuredSegment.effectStages);

    if (logger_ != nullptr)
    {
        logger_->trace("Upserting runtime segment {}: enabled={} mode={} paletteSource={} paletteParams={} stages={}",
                       configuredSegment.segmentKey, configuredSegment.enabled,
                       std::string(renderModeName(configuredSegment.renderMode)), configuredSegment.paletteSource,
                       configuredSegment.paletteParameters.size(), configuredSegment.effectStages.size());
    }

    if (!resolveSegmentPixels(runtimeSegment, segmentDefinition))
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Failed to resolve pixels for segment: {}", configuredSegment.segmentKey);
        }
        return false;
    }

    resetSegmentRuntime(runtimeSegment);
    runtimeSegments_[runtimeSegment.segmentKey] = std::move(runtimeSegment);
    return true;
}

bool RenderPipeline::addOrUpdateOutput(const AddOutputRenderCommand& command)
{
    const std::string_view key = command.outputKey;
    if (key.empty())
    {
        return false;
    }

    const JsonObjectConst config = command.outputConfig.as<JsonObjectConst>();
    if (config.isNull())
    {
        return false;
    }

    const auto output = lumalink::json::deserialize<OutputDefinition, OutputDefinitionSpec>(JsonVariantConst(config));
    if (!output.has_value())
    {
        return false;
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> bus = outputFactory_.buildBus(*output);
    if (bus == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Failed to build render output: {}", std::string(key));
        }

        return false;
    }

    bus->setBrightness(globalBrightness_);

    return adoptOutputBus(std::string(key), std::move(bus));
}

bool RenderPipeline::deleteOutput(const DeleteOutputRenderCommand& command)
{
    outputs_.erase(command.outputKey);

    if (logger_ != nullptr)
    {
        logger_->info("Deleted render output: {}", command.outputKey);
    }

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
    const bool result = upsertRuntimeSegment(command.configuredSegment, command.segmentDefinition);
    if (logger_ != nullptr)
    {
        if (result)
        {
            const bool hasDef = command.segmentDefinition.has_value();
            logger_->info("{} runtime segment: {} (definition={})",
                          runtimeSegments_.count(command.configuredSegment.segmentKey) ? "Updated" : "Added",
                          command.configuredSegment.segmentKey,
                          hasDef ? command.segmentDefinition->key : "none");
        }
        else
        {
            logger_->warn("Failed to upsert runtime segment: {}", command.configuredSegment.segmentKey);
        }
    }
    return result;
}

bool RenderPipeline::deleteSegment(const DeleteSegmentRenderCommand& command)
{
    const auto runtimeSegmentIterator = runtimeSegments_.find(command.segmentKey);
    if (runtimeSegmentIterator == runtimeSegments_.end())
    {
        return false;
    }

    if (runtimeSegmentIterator->second.pixels.size() != 0U)
    {
        clearOutputPixels(runtimeSegmentIterator->second.pixels);
        pendingOutputShow_ = true;
    }

    runtimeSegments_.erase(runtimeSegmentIterator);

    if (logger_ != nullptr)
    {
        logger_->info("Deleted runtime segment: {}", command.segmentKey);
    }

    return true;
}

bool RenderPipeline::setGlobalLightState(const SetGlobalLightStateRenderCommand& command)
{
    if (logger_ != nullptr && globalLightEnabled_ != command.enabled)
    {
        logger_->info("Global light state: {}", command.enabled ? "on" : "off");
    }
    globalLightEnabled_ = command.enabled;
    pendingOutputShow_ = true;
    return true;
}

bool RenderPipeline::setGlobalBrightness(const SetGlobalBrightnessRenderCommand& command)
{
    if (logger_ != nullptr && globalBrightness_ != command.brightness)
    {
        logger_->debug("Global brightness: {} -> {}", globalBrightness_, command.brightness);
    }
    globalBrightness_ = command.brightness;

    for (auto& [key, output] : outputs_)
    {
        (void)key;
        if (output.bus != nullptr)
        {
            output.bus->setBrightness(globalBrightness_);
        }
    }

    pendingOutputShow_ = true;
    return true;
}

bool RenderPipeline::setSegmentRenderMode(const SetSegmentRenderModeRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    if (logger_ != nullptr)
    {
        logger_->debug("Segment {} render mode: {}", command.segmentKey, static_cast<int>(command.renderMode));
    }
    runtimeSegment->renderMode = command.renderMode;
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::setSegmentEnabled(const SetSegmentEnabledRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr)
    {
        return false;
    }

    if (logger_ != nullptr && runtimeSegment->enabled != command.enabled)
    {
        logger_->debug("Segment {}: enabled={}", command.segmentKey, command.enabled);
    }
    runtimeSegment->enabled = command.enabled;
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

    if (logger_ != nullptr)
    {
        logger_->debug("Segment {} palette: source={} params={}", command.segmentKey, command.paletteSource,
                       command.paletteParameters.size());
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

    if (logger_ != nullptr)
    {
        logger_->debug("Segment {} effect stage[{}]: effectId={} enabled={}", command.segmentKey, command.stageIndex,
                       command.effectStage.requestedEffectId, command.effectStage.enabled);
    }
    while (runtimeSegment->effectStages.size() <= command.stageIndex)
    {
        runtimeSegment->effectStages.push_back(nullptr);
    }

    runtimeSegment->effectStages[command.stageIndex] = makeEffectStageRuntime(command.effectStage);
    resetSegmentRuntime(*runtimeSegment);
    return true;
}

bool RenderPipeline::deleteSegmentEffectStage(const DeleteSegmentEffectStageRenderCommand& command)
{
    RenderSegmentState* runtimeSegment = findRuntimeSegment(command.segmentKey);
    if (runtimeSegment == nullptr || command.stageIndex >= runtimeSegment->effectStages.size())
    {
        return false;
    }

    if (logger_ != nullptr)
    {
        logger_->debug("Segment {} deleted effect stage[{}]", command.segmentKey, command.stageIndex);
    }
    runtimeSegment->effectStages.erase(runtimeSegment->effectStages.begin() +
                                       static_cast<std::ptrdiff_t>(command.stageIndex));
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

    if (!runtimeSegment->enabled || runtimeSegment->renderMode != SegmentRenderMode::External ||
        runtimeSegment->pixels.size() == 0U)
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Ignored external display update for segment {}: enabled={} mode={} pixels={}",
                           command.segmentKey, runtimeSegment->enabled,
                           std::string(renderModeName(runtimeSegment->renderMode)), runtimeSegment->pixels.size());
        }
        return true;
    }

    copyDisplayBufferToPixels(command.colors, runtimeSegment->pixels);
    runtimeSegment->offPixelsCleared = false;
    pendingOutputShow_ = true;
    return true;
}

bool RenderPipeline::applyCommand(const RenderCommand& command)
{
    if (logger_ != nullptr)
    {
        logger_->trace("Applying render command: {}", std::string(renderCommandTypeName(command.typeCode())));
    }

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

        case RenderCommandType::SetGlobalLightState:
            return setGlobalLightState(static_cast<const SetGlobalLightStateRenderCommand&>(command));

        case RenderCommandType::SetGlobalBrightness:
            return setGlobalBrightness(static_cast<const SetGlobalBrightnessRenderCommand&>(command));

        case RenderCommandType::SetSegmentEnabled:
            return setSegmentEnabled(static_cast<const SetSegmentEnabledRenderCommand&>(command));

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
    }

    return false;
}

void RenderPipeline::clearOutputPixels(lw::PixelView<lw::Color>& pixels) const
{
    for (std::size_t index = 0; index < pixels.size(); ++index)
    {
        pixels[index] = lw::Color{};
    }
}

void RenderPipeline::copyDisplayBufferToPixels(const std::span<const lw::Color> colors,
                                               lw::PixelView<lw::Color>& pixels) const
{
    const std::size_t copyCount = std::min(colors.size(), static_cast<std::size_t>(pixels.size()));
    for (std::size_t index = 0; index < copyCount; ++index)
    {
        pixels[index] = colors[index];
    }

    for (std::size_t index = copyCount; index < pixels.size(); ++index)
    {
        pixels[index] = lw::Color{};
    }
}

bool RenderPipeline::showOutputs()
{
    static constexpr uint32_t BusySkipWarningThreshold = 60;
    bool showedAny = false;

    for (auto& [key, output] : outputs_)
    {
        if (output.bus == nullptr)
        {
            output.busySkipCount = 0;
            if (logger_ != nullptr)
            {
                logger_->trace("Render output {} has no bus bound", std::string(key));
            }
            continue;
        }

        if (!output.bus->isReadyToUpdate())
        {
            ++output.busySkipCount;

            if (logger_ != nullptr && output.busySkipCount == BusySkipWarningThreshold)
            {
                logger_->warn("Render output is not ready to update: {}", std::string(key));
            }

            continue;
        }

        if (logger_ != nullptr && output.busySkipCount >= BusySkipWarningThreshold)
        {
            logger_->info("Render output resumed after skipped updates: {} (skipped={})", std::string(key), output.busySkipCount);
        }

        if (!globalLightEnabled_)
        {
            clearOutputPixels(output.bus->pixels());
        }

        if (logger_ != nullptr)
        {
            logger_->trace("Showing render output {}: brightness={} pixelCount={} globalLightEnabled={}",
                           std::string(key), globalBrightness_, output.bus->pixels().size(), globalLightEnabled_);
        }
        output.bus->show();
        output.busySkipCount = 0;
        showedAny = true;
    }

    return showedAny;
}

bool RenderPipeline::loop()
{
    const uint32_t tick = pipelineTickIndex_++;

    if (logger_ != nullptr)
    {
        logger_->trace("Render loop tick {}: outputs={} runtimeSegments={} pendingShow={}", tick, outputs_.size(),
                       runtimeSegments_.size(), pendingOutputShow_);
    }

    if (outputs_.empty() || (runtimeSegments_.empty() && !pendingOutputShow_))
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Render loop idle at tick {}: outputsEmpty={} runtimeSegmentsEmpty={} pendingShow={}", tick,
                           outputs_.empty(), runtimeSegments_.empty(), pendingOutputShow_);
        }

        if (!idleStatePublished_)
        {
            notifyPostRenderCallbacks();
            idleStatePublished_ = true;
        }

        (void)commandQueueDrainer_.drain();
        return false;
    }

    idleStatePublished_ = false;

    const bool rendered = frameRenderer_.renderDueFrame(tick);
    if (logger_ != nullptr)
    {
        logger_->trace("Render loop tick {} frameRenderer result: rendered={} pendingShowNow={}", tick, rendered,
                       pendingOutputShow_);
    }
    notifyPostRenderCallbacks();

    if (!commandQueueDrainer_.drain())
    {
        if (logger_ != nullptr)
        {
            logger_->trace("Render loop tick {} halted after command drain returned false", tick);
        }
        return false;
    }

    return rendered;
}

void RenderPipeline::notifyPostRenderCallbacks() const
{
    for (const PostRenderCallbackRegistration& registration : postRenderCallbacks_)
    {
        if (!registration.callback)
        {
            continue;
        }

        registration.callback(*this);
    }
}

} // namespace lumalink