#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "control/contracts/rendering/RenderingJsonPersistence.h"
#include "kernel/EffectManager.h"

namespace
{

constexpr std::string_view AllSegmentsWildcard = "*";

[[nodiscard]] std::string_view outputConfigKey(const PicoLED::OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

[[nodiscard]] PicoLED::ConfiguredRenderSegmentState
makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    PicoLED::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] PicoLED::RenderStateConfig buildRenderStateConfig(
    const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
    const std::function<PicoLED::SegmentRenderStateConfig(const PicoLED::ConfiguredRenderSegmentState&)>&
        convertSegment)
{
    PicoLED::RenderStateConfig config;
    config.segments.reserve(segments.size());

    for (const PicoLED::ConfiguredRenderSegmentState& segment : segments)
    {
        config.segments.push_back(convertSegment(segment));
    }

    return config;
}

[[nodiscard]] bool containsConfiguredSegment(const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
                                             const std::string_view segmentKey)
{
    return std::any_of(segments.begin(), segments.end(),
                       [segmentKey](const PicoLED::ConfiguredRenderSegmentState& segment)
                       { return segment.segmentKey == segmentKey; });
}

[[nodiscard]] const PicoLED::ConfiguredRenderSegmentState*
findConfiguredSegment(const std::span<const PicoLED::ConfiguredRenderSegmentState> segments,
                      const std::string_view segmentKey)
{
    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [segmentKey](const PicoLED::ConfiguredRenderSegmentState& segment)
                                       { return segment.segmentKey == segmentKey; });

    if (iterator == segments.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

[[nodiscard]] const PicoLED::OutputConfig* findOutputConfig(const PicoLED::OutputsConfig& outputsConfig,
                                                            const std::string_view outputKey)
{
    const auto iterator = std::find_if(outputsConfig.outputs.begin(), outputsConfig.outputs.end(),
                                       [outputKey](const PicoLED::OutputConfig& outputConfig)
                                       { return outputConfigKey(outputConfig) == outputKey; });

    if (iterator == outputsConfig.outputs.end())
    {
        return nullptr;
    }

    return &(*iterator);
}

[[nodiscard]] PicoLED::ConfiguredRenderEffectStage makeDisabledConfiguredRenderEffectStage()
{
    return PicoLED::makeConfiguredRenderEffectStage({}, {}, false);
}

[[nodiscard]] bool isHexColorString(const std::string& value)
{
    if (value.size() != 7 || value[0] != '#')
    {
        return false;
    }

    return std::all_of(value.begin() + 1, value.end(),
                       [](const char character)
                       {
                           return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f') ||
                                  (character >= 'A' && character <= 'F');
                       });
}

void publishRenderCommands(PicoLED::IRenderCommandQueue* renderCommandQueue, PicoLED::RenderCommandBatch&& commandBatch)
{
    if (renderCommandQueue == nullptr || commandBatch.empty())
    {
        return;
    }

    (void)renderCommandQueue->enqueue(std::move(commandBatch));
}

[[nodiscard]] std::vector<PicoLED::RenderPaletteParameterDto>
toPaletteParameterDtos(const std::span<const PicoLED::RenderPaletteParameterConfig> parameters)
{
    std::vector<PicoLED::RenderPaletteParameterDto> paletteParameters;
    paletteParameters.reserve(parameters.size());
    for (const PicoLED::RenderPaletteParameterConfig& parameter : parameters)
    {
        paletteParameters.push_back(PicoLED::RenderPaletteParameterDto{parameter.id, parameter.value});
    }

    return paletteParameters;
}

[[nodiscard]] std::vector<PicoLED::RenderEffectParameterDto>
toEffectParameterDtos(const std::span<const PicoLED::RenderEffectParameterConfig> parameters)
{
    std::vector<PicoLED::RenderEffectParameterDto> effectParameters;
    effectParameters.reserve(parameters.size());
    for (const PicoLED::RenderEffectParameterConfig& parameter : parameters)
    {
        effectParameters.push_back(PicoLED::RenderEffectParameterDto{parameter.id, parameter.value});
    }

    return effectParameters;
}

[[nodiscard]] PicoLED::ConfiguredRenderEffectStage
toConfiguredEffectStage(const PicoLED::RenderEffectStageConfig& stageConfig)
{
    PicoLED::ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = stageConfig.effectId;
    stage.enabled = stageConfig.enabled;
    stage.parameterValues = toEffectParameterDtos(stageConfig.parameters);
    return stage;
}

[[nodiscard]] std::vector<PicoLED::ConfiguredRenderEffectStage>
toConfiguredEffectStages(const std::span<const PicoLED::RenderEffectStageConfig> stages)
{
    std::vector<PicoLED::ConfiguredRenderEffectStage> configuredStages;
    configuredStages.reserve(stages.size());
    for (const PicoLED::RenderEffectStageConfig& stageConfig : stages)
    {
        configuredStages.push_back(toConfiguredEffectStage(stageConfig));
    }

    return configuredStages;
}

} // namespace

namespace PicoLED
{

class RenderingManager::OutputQueryHandler
    : public IQueryHandler<RenderingControl::GetOutputQuery, RenderingControl::OutputReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::OutputReadModel> execute(const RenderingControl::GetOutputQuery& query,
                                                           const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::OutputReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Output query handler is not initialized");
        }

        const auto output = renderingManager_->findConfiguredOutput(query.outputKey);
        if (!output.has_value())
        {
            return QueryResult<RenderingControl::OutputReadModel>::failure(
                context.correlationId, "RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
        }

        RenderingControl::OutputReadModel model;
        model.schemaVersion = 1;
        model.stateVersion = renderingManager_->stateVersion();
        model.output = std::move(*output);
        return QueryResult<RenderingControl::OutputReadModel>::success(std::move(model), context.correlationId,
                                                                       "Output snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SegmentDefinitionQueryHandler
    : public IQueryHandler<RenderingControl::GetSegmentDefinitionQuery, RenderingControl::SegmentDefinitionReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::SegmentDefinitionReadModel>
    execute(const RenderingControl::GetSegmentDefinitionQuery& query, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::SegmentDefinitionReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE",
                "Segment definition query handler is not initialized");
        }

        const auto segment = renderingManager_->findConfiguredSegmentDefinition(query.segmentKey);
        if (!segment.has_value())
        {
            return QueryResult<RenderingControl::SegmentDefinitionReadModel>::failure(
                context.correlationId, "RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
        }

        RenderingControl::SegmentDefinitionReadModel model;
        model.schemaVersion = 1;
        model.stateVersion = renderingManager_->stateVersion();
        model.segment = std::move(*segment);
        return QueryResult<RenderingControl::SegmentDefinitionReadModel>::success(
            std::move(model), context.correlationId, "Segment definition snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SegmentStateQueryHandler
    : public IQueryHandler<RenderingControl::GetSegmentStateQuery, RenderingControl::SegmentRenderStateReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::SegmentRenderStateReadModel>
    execute(const RenderingControl::GetSegmentStateQuery& query, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::SegmentRenderStateReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Segment state query handler is not initialized");
        }

        const auto segment = renderingManager_->findConfiguredSegmentState(query.segmentKey);
        if (!segment.has_value())
        {
            return QueryResult<RenderingControl::SegmentRenderStateReadModel>::failure(
                context.correlationId, "RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
        }

        RenderingControl::SegmentRenderStateReadModel model;
        model.schemaVersion = 1;
        model.stateVersion = renderingManager_->stateVersion();
        model.segment = std::move(*segment);
        return QueryResult<RenderingControl::SegmentRenderStateReadModel>::success(
            std::move(model), context.correlationId, "Segment state snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::AddOutputCommandHandler : public ICommandHandler<RenderingControl::AddOutputCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::AddOutputCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Output command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->addOutput(command.output))
        {
            return CommandResult::failure(context.correlationId, "OUTPUT_ADD_FAILED", "Output add was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Output updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::RemoveOutputCommandHandler : public ICommandHandler<RenderingControl::RemoveOutputCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::RemoveOutputCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Output command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->removeOutput(command.outputKey))
        {
            return CommandResult::failure(context.correlationId, "OUTPUT_REMOVE_FAILED", "Output remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Output removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::AddSegmentDefinitionCommandHandler
    : public ICommandHandler<RenderingControl::AddSegmentDefinitionCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::AddSegmentDefinitionCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->addSegmentDefinition(command.segment))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_ADD_FAILED", "Segment add was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::RemoveSegmentDefinitionCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentDefinitionCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::RemoveSegmentDefinitionCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->removeSegmentDefinition(command.segmentKey))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_REMOVE_FAILED",
                                          "Segment remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::UpsertSegmentStateCommandHandler
    : public ICommandHandler<RenderingControl::UpsertSegmentStateCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::UpsertSegmentStateCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment state command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->upsertSegmentState(command.segmentKey))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_STATE_UPSERT_FAILED",
                                          "Segment state update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment state updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::RemoveSegmentStateCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentStateCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::RemoveSegmentStateCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment state command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->removeSegmentState(command.segmentKey))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_STATE_REMOVE_FAILED",
                                          "Segment state remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment state removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SetSegmentRenderModeCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentRenderModeCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::SetSegmentRenderModeCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment render mode command handler is not initialized");
        }

        SegmentRenderMode renderMode = SegmentRenderMode::Effect;
        if (!tryParseSegmentRenderMode(command.renderMode, renderMode))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_RENDER_MODE_INVALID",
                                          "Segment render mode update was rejected");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->setSegmentRenderMode(command.segmentKey, renderMode))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_RENDER_MODE_SET_FAILED",
                                          "Segment render mode update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment render mode updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SetSegmentPaletteCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentPaletteCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::SetSegmentPaletteCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment palette command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->setSegmentPalette(command.segmentKey, command.paletteSource,
                                                  toPaletteParameterDtos(command.paletteParameters)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_PALETTE_SET_FAILED",
                                          "Segment palette update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment palette updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SetSegmentEffectStageCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEffectStageCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::SetSegmentEffectStageCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stage command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->setSegmentEffectStage(command.segmentKey, command.stageIndex,
                                                      toConfiguredEffectStage(command.effectStage)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGE_SET_FAILED",
                                          "Segment effect stage update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment effect stage updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::RemoveSegmentEffectStageCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentEffectStageCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::RemoveSegmentEffectStageCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stage command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->removeSegmentEffectStage(command.segmentKey, command.stageIndex))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGE_REMOVE_FAILED",
                                          "Segment effect stage remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment effect stage removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SetSegmentEffectStagesCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEffectStagesCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::SetSegmentEffectStagesCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stages command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->stateVersion();
        if (!renderingManager_->setSegmentEffectStages(command.segmentKey,
                                                       toConfiguredEffectStages(command.effectStages)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGES_SET_FAILED",
                                          "Segment effect stages update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion, renderingManager_->stateVersion(),
                                      "Segment effect stages updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingManager::SetSegmentDisplayCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentDisplayCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandExecutionResult execute(const RenderingControl::SetSegmentDisplayCommand& command,
                                   const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment display command handler is not initialized");
        }

        const uint32_t stateVersion = renderingManager_->stateVersion();
        if (!renderingManager_->setSegmentDisplay(command.segmentKey, command.colors))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_DISPLAY_SET_FAILED",
                                          "Segment display update was rejected");
        }

        return CommandResult::success(context.correlationId, stateVersion, stateVersion, "Segment display updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

void RenderingManager::bindEffectManager(const EffectManager& effectManager)
{
    effectManager_ = &effectManager;
}

void RenderingManager::bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue)
{
    renderCommandQueue_ = &renderCommandQueue;

    if (initialized_)
    {
        publishFullState();
    }
}

bool RenderingManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    outputsConfig_ = RenderingManagerSerialization::readOutputsConfigDocument(configurationManager_);
    segmentConfig_ = RenderingManagerSerialization::readSegmentConfigDocument(configurationManager_);
    const RenderStateConfig persistedRenderState =
        RenderingManagerSerialization::readRenderStateConfigDocument(configurationManager_);

    ConfiguredRenderStateStore candidate;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
        {
            const auto iterator =
                std::find_if(persistedRenderState.segments.begin(), persistedRenderState.segments.end(),
                             [&definition](const SegmentRenderStateConfig& segment)
                             { return segment.segmentKey == definition.key; });

            if (iterator != persistedRenderState.segments.end())
            {
                (void)candidate.upsertSegment(toConfiguredRenderSegment(*iterator));
            }
            else
            {
                (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(definition.key));
            }
        }
    }
    else
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            (void)candidate.upsertSegment(toConfiguredRenderSegment(persistedSegment));
        }
    }

    const RenderStateConfig normalizedRenderState =
        buildRenderStateConfig(candidate.segments(), [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); });
    if (!(normalizedRenderState == persistedRenderState) &&
        !RenderingManagerSerialization::writeRenderStateConfigDocument(configurationManager_, normalizedRenderState))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    initialized_ = true;
    publishFullState();
    return initialized_;
}

bool RenderingManager::ready() const
{
    return initialized_;
}

void RenderingManager::bindControlHandlers()
{
    static OutputQueryHandler outputQueryHandler;
    static SegmentDefinitionQueryHandler segmentDefinitionQueryHandler;
    static SegmentStateQueryHandler segmentStateQueryHandler;
    static AddOutputCommandHandler addOutputCommandHandler;
    static RemoveOutputCommandHandler removeOutputCommandHandler;
    static AddSegmentDefinitionCommandHandler addSegmentDefinitionCommandHandler;
    static RemoveSegmentDefinitionCommandHandler removeSegmentDefinitionCommandHandler;
    static UpsertSegmentStateCommandHandler upsertSegmentStateCommandHandler;
    static RemoveSegmentStateCommandHandler removeSegmentStateCommandHandler;
    static SetSegmentRenderModeCommandHandler setSegmentRenderModeCommandHandler;
    static SetSegmentPaletteCommandHandler setSegmentPaletteCommandHandler;
    static SetSegmentEffectStageCommandHandler setSegmentEffectStageCommandHandler;
    static RemoveSegmentEffectStageCommandHandler removeSegmentEffectStageCommandHandler;
    static SetSegmentEffectStagesCommandHandler setSegmentEffectStagesCommandHandler;
    static SetSegmentDisplayCommandHandler setSegmentDisplayCommandHandler;

    outputQueryHandler.bind(this);
    segmentDefinitionQueryHandler.bind(this);
    segmentStateQueryHandler.bind(this);
    addOutputCommandHandler.bind(this);
    removeOutputCommandHandler.bind(this);
    addSegmentDefinitionCommandHandler.bind(this);
    removeSegmentDefinitionCommandHandler.bind(this);
    upsertSegmentStateCommandHandler.bind(this);
    removeSegmentStateCommandHandler.bind(this);
    setSegmentRenderModeCommandHandler.bind(this);
    setSegmentPaletteCommandHandler.bind(this);
    setSegmentEffectStageCommandHandler.bind(this);
    removeSegmentEffectStageCommandHandler.bind(this);
    setSegmentEffectStagesCommandHandler.bind(this);
    setSegmentDisplayCommandHandler.bind(this);

    outputQueryHandler_ = &outputQueryHandler;
    segmentDefinitionQueryHandler_ = &segmentDefinitionQueryHandler;
    segmentStateQueryHandler_ = &segmentStateQueryHandler;
    addOutputCommandHandler_ = &addOutputCommandHandler;
    removeOutputCommandHandler_ = &removeOutputCommandHandler;
    addSegmentDefinitionCommandHandler_ = &addSegmentDefinitionCommandHandler;
    removeSegmentDefinitionCommandHandler_ = &removeSegmentDefinitionCommandHandler;
    upsertSegmentStateCommandHandler_ = &upsertSegmentStateCommandHandler;
    removeSegmentStateCommandHandler_ = &removeSegmentStateCommandHandler;
    setSegmentRenderModeCommandHandler_ = &setSegmentRenderModeCommandHandler;
    setSegmentPaletteCommandHandler_ = &setSegmentPaletteCommandHandler;
    setSegmentEffectStageCommandHandler_ = &setSegmentEffectStageCommandHandler;
    removeSegmentEffectStageCommandHandler_ = &removeSegmentEffectStageCommandHandler;
    setSegmentEffectStagesCommandHandler_ = &setSegmentEffectStagesCommandHandler;
    setSegmentDisplayCommandHandler_ = &setSegmentDisplayCommandHandler;
}

bool RenderingManager::registerControlHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    bindControlHandlers();

    return commands.registerHandler<RenderingControl::AddOutputCommand>(owner, *addOutputCommandHandler_) &&
           commands.registerHandler<RenderingControl::AddSegmentDefinitionCommand>(
               owner, *addSegmentDefinitionCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveOutputCommand>(owner, *removeOutputCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentDefinitionCommand>(
               owner, *removeSegmentDefinitionCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentEffectStageCommand>(
               owner, *removeSegmentEffectStageCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentStateCommand>(owner,
                                                                                 *removeSegmentStateCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentDisplayCommand>(owner,
                                                                                *setSegmentDisplayCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectStageCommand>(
               owner, *setSegmentEffectStageCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectStagesCommand>(
               owner, *setSegmentEffectStagesCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentPaletteCommand>(owner,
                                                                                *setSegmentPaletteCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentRenderModeCommand>(
               owner, *setSegmentRenderModeCommandHandler_) &&
           commands.registerHandler<RenderingControl::UpsertSegmentStateCommand>(owner,
                                                                                 *upsertSegmentStateCommandHandler_) &&
           queries.registerHandler<RenderingControl::GetOutputQuery, RenderingControl::OutputReadModel>(
               owner, *outputQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetSegmentDefinitionQuery,
                                   RenderingControl::SegmentDefinitionReadModel>(owner,
                                                                                 *segmentDefinitionQueryHandler_) &&
           queries
               .registerHandler<RenderingControl::GetSegmentStateQuery, RenderingControl::SegmentRenderStateReadModel>(
                   owner, *segmentStateQueryHandler_);
}

bool RenderingManager::registerControlCatalog(ControlCatalogProvider& catalog, const std::string_view provider) const
{
    return catalog.registerCommandContract<RenderingControl::AddOutputCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::AddSegmentDefinitionCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::RemoveOutputCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::RemoveSegmentDefinitionCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::RemoveSegmentEffectStageCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::RemoveSegmentStateCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentDisplayCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentEffectStageCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentEffectStagesCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentRenderModeCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::UpsertSegmentStateCommand>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetOutputQuery, RenderingControl::OutputReadModel>(
               provider) &&
           catalog.registerQueryContract<RenderingControl::GetSegmentDefinitionQuery,
                                         RenderingControl::SegmentDefinitionReadModel>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetSegmentStateQuery,
                                         RenderingControl::SegmentRenderStateReadModel>(provider);
}

bool RenderingManager::registerControlDispatcher(ControlDispatcher& dispatcher, const std::string_view provider) const
{
    return dispatcher.registerCommand<RenderingControl::AddOutputCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::AddSegmentDefinitionCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::RemoveOutputCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::RemoveSegmentDefinitionCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::RemoveSegmentEffectStageCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::RemoveSegmentStateCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentDisplayCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentEffectStageCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentEffectStagesCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentRenderModeCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::UpsertSegmentStateCommand>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetOutputQuery, RenderingControl::OutputReadModel>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetSegmentDefinitionQuery,
                                    RenderingControl::SegmentDefinitionReadModel>(provider) &&
           dispatcher
               .registerQuery<RenderingControl::GetSegmentStateQuery, RenderingControl::SegmentRenderStateReadModel>(
                   provider);
}

bool RenderingManager::addOutput(OutputConfig outputConfig)
{
    if (!initialized_)
    {
        return false;
    }

    const std::string outputKey(outputConfigKey(outputConfig));
    if (outputKey.empty())
    {
        return false;
    }

    OutputsConfig nextOutputs = outputsConfig_;
    bool replaced = false;
    for (OutputConfig& existingOutput : nextOutputs.outputs)
    {
        if (outputConfigKey(existingOutput) == outputKey)
        {
            existingOutput = std::move(outputConfig);
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        nextOutputs.outputs.push_back(std::move(outputConfig));
    }

    if (!RenderingManagerSerialization::writeOutputsConfigDocument(configurationManager_, nextOutputs))
    {
        return false;
    }

    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U,
                                                     configuredState_.mappingGeneration());

    outputsConfig_ = std::move(nextOutputs);
    configuredState_ = std::move(nextConfiguredState);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<AddOutputRenderCommand>(*findOutputConfig(outputsConfig_, outputKey),
                                                                    configuredState_.outputGeneration(),
                                                                    configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::removeOutput(const std::string_view outputKey)
{
    if (!initialized_ || !hasOutputDefinition(outputKey))
    {
        return false;
    }

    OutputsConfig nextOutputs = outputsConfig_;
    std::erase_if(nextOutputs.outputs,
                  [outputKey](const OutputConfig& outputConfig) { return outputConfigKey(outputConfig) == outputKey; });

    SegmentConfig nextSegmentConfig = segmentConfig_;
    ConfiguredRenderStateStore nextConfiguredState = configuredState_;
    removeSegmentsMappedToOutput(outputKey, nextSegmentConfig, nextConfiguredState);

    const uint32_t nextMappingGeneration =
        configuredState_.mappingGeneration() +
        (nextSegmentConfig.segments.size() == segmentConfig_.segments.size() ? 0U : 1U);
    (void)nextConfiguredState.setTopologyGenerations(configuredState_.outputGeneration() + 1U, nextMappingGeneration);

    if (!RenderingManagerSerialization::writeOutputsConfigDocument(configurationManager_, nextOutputs))
    {
        return false;
    }

    if (nextSegmentConfig.segments.size() != segmentConfig_.segments.size() &&
        !RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    if (!persistConfiguredState(nextConfiguredState))
    {
        return false;
    }

    outputsConfig_ = std::move(nextOutputs);
    segmentConfig_ = std::move(nextSegmentConfig);
    configuredState_ = std::move(nextConfiguredState);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteOutputRenderCommand>(
            std::string(outputKey), configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::addSegmentDefinition(SegmentDefinitionConfig segmentDefinition)
{
    if (!initialized_ || !segmentDefinitionReferencesKnownOutputs(segmentDefinition) || segmentDefinition.key.empty())
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    bool replaced = false;
    for (SegmentDefinitionConfig& existingDefinition : nextSegmentConfig.segments)
    {
        if (existingDefinition.key == segmentDefinition.key)
        {
            existingDefinition = segmentDefinition;
            replaced = true;
            break;
        }
    }

    if (!replaced)
    {
        nextSegmentConfig.segments.push_back(segmentDefinition);
    }

    if (!RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!containsConfiguredSegment(candidate.segments(), segmentDefinition.key))
    {
        (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(segmentDefinition.key));
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    (void)candidate.setTopologyGenerations(configuredState_.outputGeneration(),
                                           configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(candidate);

    if (renderCommandQueue_ != nullptr)
    {
        const ConfiguredRenderSegmentState* configuredSegment =
            findConfiguredSegment(configuredState_.segments(), segmentDefinition.key);
        if (configuredSegment != nullptr)
        {
            RenderCommandBatch commands;
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(
                *configuredSegment, std::optional<SegmentDefinitionConfig>(std::move(segmentDefinition)),
                configuredState_.mappingGeneration()));
            publishRenderCommands(renderCommandQueue_, std::move(commands));
        }
    }

    return true;
}

bool RenderingManager::removeSegmentDefinition(const std::string_view segmentKey)
{
    if (!initialized_ || !hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    SegmentConfig nextSegmentConfig = segmentConfig_;
    std::erase_if(nextSegmentConfig.segments,
                  [segmentKey](const SegmentDefinitionConfig& definition) { return definition.key == segmentKey; });

    if (!RenderingManagerSerialization::writeSegmentConfigDocument(configurationManager_, nextSegmentConfig))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    segmentConfig_ = std::move(nextSegmentConfig);
    (void)candidate.setTopologyGenerations(configuredState_.outputGeneration(),
                                           configuredState_.mappingGeneration() + 1U);
    configuredState_ = std::move(candidate);

    if (renderCommandQueue_ != nullptr)
    {
        RenderCommandBatch commands;
        commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(std::string(segmentKey),
                                                                        configuredState_.mappingGeneration()));
        publishRenderCommands(renderCommandQueue_, std::move(commands));
    }

    return true;
}

bool RenderingManager::upsertSegmentState(const std::string_view segmentKey)
{
    if (!initialized_ || segmentKey.empty())
    {
        return false;
    }

    if (!segmentConfig_.segments.empty() && !hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    return upsertSegment(makeDefaultConfiguredRenderSegment(segmentKey));
}

bool RenderingManager::removeSegmentState(const std::string_view segmentKey)
{
    return removeSegment(segmentKey);
}

uint32_t RenderingManager::stateVersion() const
{
    return configuredState_.stateVersion();
}

uint32_t RenderingManager::outputGeneration() const
{
    return configuredState_.outputGeneration();
}

uint32_t RenderingManager::mappingGeneration() const
{
    return configuredState_.mappingGeneration();
}

std::optional<OutputConfig> RenderingManager::findConfiguredOutput(const std::string_view outputKey) const
{
    for (const OutputConfig& output : outputsConfig_.outputs)
    {
        if (outputConfigKey(output) == outputKey)
        {
            return output;
        }
    }

    return std::nullopt;
}

std::optional<SegmentDefinitionConfig>
RenderingManager::findConfiguredSegmentDefinition(const std::string_view segmentKey) const
{
    for (const SegmentDefinitionConfig& segment : segmentConfig_.segments)
    {
        if (segment.key == segmentKey)
        {
            return segment;
        }
    }

    return std::nullopt;
}

std::optional<SegmentRenderStateConfig>
RenderingManager::findConfiguredSegmentState(const std::string_view segmentKey) const
{
    for (const ConfiguredRenderSegmentState& segment : configuredState_.segments())
    {
        if (segment.segmentKey == segmentKey)
        {
            return toSegmentRenderStateConfig(segment);
        }
    }

    return std::nullopt;
}

bool RenderingManager::upsertSegment(ConfiguredRenderSegmentState segment)
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty() && !hasSegmentDefinition(segment.segmentKey))
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.upsertSegment(std::move(segment)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    if (hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::clear()
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.clear())
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentRenderMode(std::string_view segmentKey, const SegmentRenderMode renderMode)
{
    if (!initialized_)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentRenderMode(target, renderMode) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentPalette(std::string_view segmentKey, std::string paletteSource,
                                         std::vector<RenderPaletteParameterDto> paletteParameters)
{
    if (!initialized_)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        changed = candidate.setSegmentPalette(target, paletteSource, paletteParameters) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex,
                                             ConfiguredRenderEffectStage effectStage)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderEffectStage normalizedStage;
    if (!normalizeEffectStage(std::move(effectStage.requestedEffectId), std::move(effectStage.parameterValues),
                              normalizedStage))
    {
        return false;
    }

    normalizedStage.enabled = effectStage.enabled;

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        while (updated.effectStages.size() <= stageIndex)
        {
            updated.effectStages.push_back(makeDisabledConfiguredRenderEffectStage());
        }
        updated.effectStages[stageIndex] = normalizedStage;

        std::vector<ConfiguredRenderEffectStage> normalizedStages;
        if (!normalizeEffectStages(updated.effectStages, normalizedStages))
        {
            return false;
        }

        updated.effectStages = std::move(normalizedStages);
        changed = candidate.upsertSegment(std::move(updated)) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentEffectStages(std::string_view segmentKey,
                                              std::vector<ConfiguredRenderEffectStage> effectStages)
{
    if (!initialized_)
    {
        return false;
    }

    std::vector<ConfiguredRenderEffectStage> normalizedStages;
    if (!normalizeEffectStages(std::move(effectStages), normalizedStages))
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr)
        {
            return false;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        updated.effectStages = normalizedStages;
        changed = candidate.upsertSegment(std::move(updated)) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::removeSegmentEffectStage(std::string_view segmentKey, const uint32_t stageIndex)
{
    if (!initialized_)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    const std::vector<ConfiguredRenderSegmentState> previousSegments = configuredState_.segments();
    ConfiguredRenderStateStore candidate = configuredState_;
    bool changed = false;
    for (const std::string& target : targets)
    {
        const ConfiguredRenderSegmentState* existingSegment = findConfiguredSegment(candidate.segments(), target);
        if (existingSegment == nullptr || stageIndex >= existingSegment->effectStages.size())
        {
            continue;
        }

        ConfiguredRenderSegmentState updated = *existingSegment;
        updated.effectStages.erase(updated.effectStages.begin() + static_cast<std::ptrdiff_t>(stageIndex));

        std::vector<ConfiguredRenderEffectStage> normalizedStages;
        if (!normalizeEffectStages(updated.effectStages, normalizedStages))
        {
            return false;
        }

        updated.effectStages = std::move(normalizedStages);
        changed = candidate.upsertSegment(std::move(updated)) || changed;
    }

    if (!changed)
    {
        return false;
    }

    if (!persistConfiguredState(candidate))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredSegmentChanges(previousSegments, configuredState_.segments());
    return true;
}

bool RenderingManager::setSegmentDisplay(std::string_view segmentKey, std::vector<Color> colors)
{
    if (!initialized_ || renderCommandQueue_ == nullptr)
    {
        return false;
    }

    const std::vector<std::string> targets = resolveSegmentMutationTargets(segmentKey);
    if (targets.empty())
    {
        return false;
    }

    RenderCommandBatch commands;
    commands.reserve(targets.size());

    for (const std::string& target : targets)
    {
        commands.push_back(std::make_unique<SetSegmentDisplayRenderCommand>(target, colors));
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
    return true;
}

bool RenderingManager::hasOutputDefinition(const std::string_view outputKey) const
{
    return std::any_of(outputsConfig_.outputs.begin(), outputsConfig_.outputs.end(),
                       [outputKey](const OutputConfig& outputConfig)
                       { return outputConfigKey(outputConfig) == outputKey; });
}

bool RenderingManager::segmentDefinitionReferencesKnownOutputs(const SegmentDefinitionConfig& definition) const
{
    return std::all_of(definition.runs.begin(), definition.runs.end(), [this](const SegmentRunConfig& run)
                       { return !run.outputKey.empty() && hasOutputDefinition(run.outputKey); });
}

void RenderingManager::removeSegmentsMappedToOutput(std::string_view outputKey, SegmentConfig& segmentConfig,
                                                    ConfiguredRenderStateStore& configuredState) const
{
    std::vector<std::string> removedSegmentKeys;

    std::erase_if(segmentConfig.segments,
                  [&removedSegmentKeys, outputKey](const SegmentDefinitionConfig& definition)
                  {
                      const bool referencesOutput =
                          std::any_of(definition.runs.begin(), definition.runs.end(),
                                      [outputKey](const SegmentRunConfig& run) { return run.outputKey == outputKey; });
                      if (referencesOutput)
                      {
                          removedSegmentKeys.push_back(definition.key);
                      }

                      return referencesOutput;
                  });

    for (const std::string& segmentKey : removedSegmentKeys)
    {
        (void)configuredState.removeSegment(segmentKey);
    }
}

void RenderingManager::publishFullState()
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    const std::span<const ConfiguredRenderSegmentState> segments = configuredState_.segments();
    RenderCommandBatch commands;
    commands.reserve(outputsConfig_.outputs.size() + segments.size() + 2U);

    for (const OutputConfig& outputConfigEntry : outputsConfig_.outputs)
    {
        commands.push_back(std::make_unique<AddOutputRenderCommand>(
            outputConfigEntry, configuredState_.outputGeneration(), configuredState_.mappingGeneration()));
    }

    if (segmentConfig_.segments.empty())
    {
        for (const ConfiguredRenderSegmentState& configuredSegment : segments)
        {
            commands.push_back(std::make_unique<AddSegmentRenderCommand>(configuredSegment, std::nullopt,
                                                                         configuredState_.mappingGeneration()));
        }

        publishRenderCommands(renderCommandQueue_, std::move(commands));
        return;
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
    {
        const ConfiguredRenderSegmentState* configuredSegment = findConfiguredSegment(segments, definition.key);
        if (configuredSegment == nullptr)
        {
            continue;
        }

        commands.push_back(std::make_unique<AddSegmentRenderCommand>(*configuredSegment,
                                                                     std::optional<SegmentDefinitionConfig>(definition),
                                                                     configuredState_.mappingGeneration()));
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

void RenderingManager::appendSegmentSnapshot(const ConfiguredRenderSegmentState& segment,
                                             RenderCommandBatch& commands) const
{
    std::optional<SegmentDefinitionConfig> definition;
    const auto iterator = std::find_if(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                                       [&segment](const SegmentDefinitionConfig& segmentDefinition)
                                       { return segmentDefinition.key == segment.segmentKey; });
    if (iterator != segmentConfig_.segments.end())
    {
        definition = *iterator;
    }

    commands.push_back(std::make_unique<AddSegmentRenderCommand>(segment, std::move(definition),
                                                                 configuredState_.mappingGeneration()));
}

void RenderingManager::publishConfiguredSegmentChanges(
    const std::vector<ConfiguredRenderSegmentState>& previousSegments,
    const std::vector<ConfiguredRenderSegmentState>& currentSegments)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    RenderCommandBatch commands;
    commands.reserve(previousSegments.size() + (currentSegments.size() * 4U));

    for (const ConfiguredRenderSegmentState& previousSegment : previousSegments)
    {
        if (!containsConfiguredSegment(currentSegments, previousSegment.segmentKey))
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(previousSegment.segmentKey,
                                                                            configuredState_.mappingGeneration()));
        }
    }

    for (const ConfiguredRenderSegmentState& currentSegment : currentSegments)
    {
        const ConfiguredRenderSegmentState* previousSegment =
            findConfiguredSegment(previousSegments, currentSegment.segmentKey);
        if (previousSegment == nullptr)
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        const bool renderModeChanged = previousSegment->renderMode != currentSegment.renderMode;
        const bool paletteChanged = previousSegment->paletteSource != currentSegment.paletteSource;
        const bool paletteParametersChanged = previousSegment->paletteParameters != currentSegment.paletteParameters;
        const bool effectStagesChanged = previousSegment->effectStages != currentSegment.effectStages;
        const bool hasTopologyDefinition = hasSegmentDefinition(currentSegment.segmentKey);
        if (hasTopologyDefinition &&
            (renderModeChanged || paletteChanged || paletteParametersChanged || effectStagesChanged))
        {
            appendSegmentSnapshot(currentSegment, commands);
            continue;
        }

        if (renderModeChanged)
        {
            commands.push_back(std::make_unique<SetSegmentRenderModeRenderCommand>(currentSegment.segmentKey,
                                                                                   currentSegment.renderMode));
        }

        if (paletteChanged || paletteParametersChanged)
        {
            commands.push_back(std::make_unique<SetSegmentPaletteRenderCommand>(
                currentSegment.segmentKey, currentSegment.paletteSource, currentSegment.paletteParameters));
        }

        if (effectStagesChanged)
        {
            commands.push_back(std::make_unique<SetSegmentEffectStagesRenderCommand>(currentSegment.segmentKey,
                                                                                     currentSegment.effectStages));
        }
    }

    publishRenderCommands(renderCommandQueue_, std::move(commands));
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                       [segmentKey](const SegmentDefinitionConfig& definition)
                       { return definition.key == segmentKey; });
}

bool RenderingManager::persistConfiguredState(const ConfiguredRenderStateStore& configuredState)
{
    return RenderingManagerSerialization::writeRenderStateConfigDocument(
        configurationManager_,
        buildRenderStateConfig(configuredState.segments(), [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectStage(std::string effectId,
                                            std::vector<RenderEffectParameterDto> effectParameters,
                                            ConfiguredRenderEffectStage& normalizedStage) const
{
    normalizedStage.requestedEffectId = std::move(effectId);
    normalizedStage.enabled = true;

    if (normalizedStage.requestedEffectId.empty() || effectManager_ == nullptr || !effectManager_->ready())
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    const Render::EffectRegistration* registration = effectManager_->find(normalizedStage.requestedEffectId);
    if (registration == nullptr)
    {
        normalizedStage.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedStage.parameterValues.reserve(registration->parameters.size());

    for (const Render::EffectParameterDescriptor& descriptor : registration->parameters)
    {
        const auto suppliedIterator = std::find_if(effectParameters.begin(), effectParameters.end(),
                                                   [&descriptor](const RenderEffectParameterDto& parameter)
                                                   { return parameter.id == descriptor.id; });

        Render::EffectParameterValue normalizedValue = descriptor.initialValue;
        if (suppliedIterator != effectParameters.end())
        {
            if (!canonicalizeParameterValue(descriptor, suppliedIterator->value, normalizedValue))
            {
                return false;
            }
        }

        normalizedStage.parameterValues.push_back(RenderEffectParameterDto{descriptor.id, std::move(normalizedValue)});
    }

    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        const auto descriptorIterator = std::find_if(registration->parameters.begin(), registration->parameters.end(),
                                                     [&parameter](const Render::EffectParameterDescriptor& descriptor)
                                                     { return descriptor.id == parameter.id; });
        if (descriptorIterator == registration->parameters.end())
        {
            return false;
        }
    }

    return true;
}

bool RenderingManager::normalizeEffectStages(std::vector<ConfiguredRenderEffectStage> effectStages,
                                             std::vector<ConfiguredRenderEffectStage>& normalizedStages) const
{
    normalizedStages.clear();
    normalizedStages.reserve(effectStages.size());

    bool foundEnabledSource = false;
    bool foundFilter = false;
    uint32_t stageIndex = 0;

    for (ConfiguredRenderEffectStage& effectStage : effectStages)
    {
        ConfiguredRenderEffectStage normalizedStage;
        normalizedStage.enabled = effectStage.enabled;

        if (!normalizeEffectStage(std::move(effectStage.requestedEffectId), std::move(effectStage.parameterValues),
                                  normalizedStage))
        {
            return false;
        }

        normalizedStage.enabled = effectStage.enabled;

        if (!normalizedStage.enabled)
        {
            normalizedStages.push_back(std::move(normalizedStage));
            continue;
        }

        Render::EffectStageKind stageKind =
            stageIndex == 0U ? Render::EffectStageKind::Source : Render::EffectStageKind::Filter;
        if (effectManager_ != nullptr && effectManager_->ready() && !normalizedStage.requestedEffectId.empty())
        {
            const Render::EffectRegistration* registration = effectManager_->find(normalizedStage.requestedEffectId);
            if (registration != nullptr)
            {
                stageKind = registration->stageKind;
            }
        }

        if (stageKind == Render::EffectStageKind::Source)
        {
            if (foundEnabledSource || foundFilter)
            {
                return false;
            }

            foundEnabledSource = true;
        }
        else
        {
            foundFilter = true;
            if (!foundEnabledSource)
            {
                return false;
            }
        }

        normalizedStages.push_back(std::move(normalizedStage));
        stageIndex += 1U;
    }

    return true;
}

bool RenderingManager::canonicalizeParameterValue(const Render::EffectParameterDescriptor& descriptor,
                                                  const Render::EffectParameterValue& value,
                                                  Render::EffectParameterValue& normalizedValue) const
{
    switch (descriptor.valueType)
    {
        case Render::EffectParameterValueType::Integer:
        {
            if (!std::holds_alternative<int32_t>(value))
            {
                return false;
            }

            const int32_t concreteValue = std::get<int32_t>(value);
            const int32_t minValue = std::holds_alternative<int32_t>(descriptor.minValue)
                                         ? std::get<int32_t>(descriptor.minValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.minValue));
            const int32_t maxValue = std::holds_alternative<int32_t>(descriptor.maxValue)
                                         ? std::get<int32_t>(descriptor.maxValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Float:
        {
            if (!std::holds_alternative<float>(value))
            {
                return false;
            }

            const float concreteValue = std::get<float>(value);
            const float minValue = std::holds_alternative<float>(descriptor.minValue)
                                       ? std::get<float>(descriptor.minValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.minValue));
            const float maxValue = std::holds_alternative<float>(descriptor.maxValue)
                                       ? std::get<float>(descriptor.maxValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Boolean:
            if (!std::holds_alternative<bool>(value))
            {
                return false;
            }

            normalizedValue = std::get<bool>(value);
            return true;

        case Render::EffectParameterValueType::Enum:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            const auto optionIterator = std::find_if(descriptor.options.begin(), descriptor.options.end(),
                                                     [&concreteValue](const Render::EffectParameterOption& option)
                                                     { return option.id == concreteValue; });
            if (optionIterator == descriptor.options.end())
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Color:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            if (!isHexColorString(concreteValue))
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }
    }

    return false;
}

std::vector<std::string> RenderingManager::resolveSegmentMutationTargets(const std::string_view segmentKey) const
{
    std::vector<std::string> targets;
    const std::span<const ConfiguredRenderSegmentState> segments = configuredState_.segments();

    if (segmentKey == AllSegmentsWildcard)
    {
        targets.reserve(segments.size());
        for (const ConfiguredRenderSegmentState& segment : segments)
        {
            targets.push_back(segment.segmentKey);
        }

        return targets;
    }

    if (containsConfiguredSegment(segments, segmentKey))
    {
        targets.emplace_back(segmentKey);
    }

    return targets;
}

ConfiguredRenderSegmentState RenderingManager::toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.renderMode = config.renderMode;
    segment.paletteSource = config.paletteSource;
    segment.paletteParameters.reserve(config.paletteParameters.size());
    for (const RenderPaletteParameterConfig& parameter : config.paletteParameters)
    {
        segment.paletteParameters.push_back(RenderPaletteParameterDto{parameter.id, parameter.value});
    }

    segment.effectStages.reserve(config.effectStages.size());
    for (const RenderEffectStageConfig& effectStageConfig : config.effectStages)
    {
        std::vector<RenderEffectParameterDto> effectParameters;
        effectParameters.reserve(effectStageConfig.parameters.size());
        for (const RenderEffectParameterConfig& parameter : effectStageConfig.parameters)
        {
            effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
        }

        ConfiguredRenderEffectStage normalizedStage;
        normalizedStage.enabled = effectStageConfig.enabled;
        if (!normalizeEffectStage(effectStageConfig.effectId, std::move(effectParameters), normalizedStage))
        {
            normalizedStage.requestedEffectId = effectStageConfig.effectId;
            normalizedStage.parameterValues.clear();
            normalizedStage.enabled = effectStageConfig.enabled;
        }

        segment.effectStages.push_back(std::move(normalizedStage));
    }

    return segment;
}

SegmentRenderStateConfig RenderingManager::toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const
{
    SegmentRenderStateConfig entry;
    entry.segmentKey = segment.segmentKey;
    entry.renderMode = segment.renderMode;
    entry.paletteSource = segment.paletteSource;
    entry.paletteParameters.reserve(segment.paletteParameters.size());
    for (const RenderPaletteParameterDto& parameter : segment.paletteParameters)
    {
        entry.paletteParameters.push_back(RenderPaletteParameterConfig{parameter.id, parameter.value});
    }
    entry.effectStages.reserve(segment.effectStages.size());
    for (const ConfiguredRenderEffectStage& effectStage : segment.effectStages)
    {
        RenderEffectStageConfig stageConfig;
        stageConfig.effectId = effectStage.requestedEffectId;
        stageConfig.enabled = effectStage.enabled;
        stageConfig.parameters.reserve(effectStage.parameterValues.size());
        for (const RenderEffectParameterDto& parameter : effectStage.parameterValues)
        {
            stageConfig.parameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
        }

        entry.effectStages.push_back(std::move(stageConfig));
    }

    return entry;
}

} // namespace PicoLED