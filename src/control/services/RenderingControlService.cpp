#include "control/services/RenderingControlService.h"

namespace PicoLED
{

namespace
{

using namespace RenderingControl;

[[nodiscard]] std::vector<RenderPaletteParameterDto>
toPaletteParameterDtos(const std::span<const RenderPaletteParameterConfig> parameters)
{
    std::vector<RenderPaletteParameterDto> paletteParameters;
    paletteParameters.reserve(parameters.size());
    for (const RenderPaletteParameterConfig& parameter : parameters)
    {
        paletteParameters.push_back(RenderPaletteParameterDto{parameter.id, parameter.value});
    }

    return paletteParameters;
}

[[nodiscard]] std::vector<RenderEffectParameterDto>
toEffectParameterDtos(const std::span<const RenderEffectParameterConfig> parameters)
{
    std::vector<RenderEffectParameterDto> effectParameters;
    effectParameters.reserve(parameters.size());
    for (const RenderEffectParameterConfig& parameter : parameters)
    {
        effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
    }

    return effectParameters;
}

[[nodiscard]] ConfiguredRenderEffectStage toConfiguredEffectStage(const RenderEffectStageConfig& stageConfig)
{
    ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = stageConfig.effectId;
    stage.enabled = stageConfig.enabled;
    stage.parameterValues = toEffectParameterDtos(stageConfig.parameters);
    return stage;
}

[[nodiscard]] std::vector<ConfiguredRenderEffectStage>
toConfiguredEffectStages(const std::span<const RenderEffectStageConfig> stages)
{
    std::vector<ConfiguredRenderEffectStage> configuredStages;
    configuredStages.reserve(stages.size());
    for (const RenderEffectStageConfig& stageConfig : stages)
    {
        configuredStages.push_back(toConfiguredEffectStage(stageConfig));
    }

    return configuredStages;
}

} // namespace

OutputsConfig RenderingControlService::buildOutputsReadModel(const RenderingManager& renderingManager)
{
    return renderingManager.configuredOutputs();
}

SegmentConfig RenderingControlService::buildSegmentReadModel(const RenderingManager& renderingManager)
{
    return renderingManager.configuredSegments();
}

RenderStateConfig RenderingControlService::buildRenderStateReadModel(const RenderingManager& renderingManager)
{
    return renderingManager.configuredRenderState();
}

uint32_t RenderingControlService::configuredStateVersion(const RenderingManager& renderingManager)
{
    return renderingManager.stateVersion();
}

class RenderingControlService::OutputsQueryHandler
    : public IQueryHandler<RenderingControl::GetOutputsConfigQuery, OutputsConfig>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<OutputsConfig> execute(const RenderingControl::GetOutputsConfigQuery&, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<OutputsConfig>::failure(context.correlationId, "RENDERING_QUERY_UNAVAILABLE",
                                                       "Outputs query handler is not initialized");
        }

        return QueryResult<OutputsConfig>::success(RenderingControlService::buildOutputsReadModel(*renderingManager_),
                                                   context.correlationId, "Outputs config snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SegmentsQueryHandler
    : public IQueryHandler<RenderingControl::GetSegmentConfigQuery, SegmentConfig>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<SegmentConfig> execute(const RenderingControl::GetSegmentConfigQuery&, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<SegmentConfig>::failure(context.correlationId, "RENDERING_QUERY_UNAVAILABLE",
                                                       "Segment query handler is not initialized");
        }

        return QueryResult<SegmentConfig>::success(RenderingControlService::buildSegmentReadModel(*renderingManager_),
                                                   context.correlationId, "Segment config snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RenderStateQueryHandler
    : public IQueryHandler<RenderingControl::GetRenderStateConfigQuery, RenderStateConfig>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderStateConfig>
    execute(const RenderingControl::GetRenderStateConfigQuery&, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderStateConfig>::failure(context.correlationId, "RENDERING_QUERY_UNAVAILABLE",
                                                           "Render state query handler is not initialized");
        }

        return QueryResult<RenderStateConfig>::success(
            RenderingControlService::buildRenderStateReadModel(*renderingManager_), context.correlationId,
            "Render state snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::AddOutputCommandHandler : public ICommandHandler<RenderingControl::AddOutputCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::AddOutputCommand& command, const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Output command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->addOutput(command.output))
        {
            return CommandResult::failure(context.correlationId, "OUTPUT_ADD_FAILED", "Output add was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Output updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RemoveOutputCommandHandler
    : public ICommandHandler<RenderingControl::RemoveOutputCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::RemoveOutputCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Output command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->removeOutput(command.outputKey))
        {
            return CommandResult::failure(context.correlationId, "OUTPUT_REMOVE_FAILED",
                                          "Output remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Output removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::AddSegmentDefinitionCommandHandler
    : public ICommandHandler<RenderingControl::AddSegmentDefinitionCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::AddSegmentDefinitionCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->addSegmentDefinition(command.segment))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_ADD_FAILED",
                                          "Segment add was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RemoveSegmentDefinitionCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentDefinitionCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::RemoveSegmentDefinitionCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->removeSegmentDefinition(command.segmentKey))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_REMOVE_FAILED",
                                          "Segment remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::UpsertSegmentStateCommandHandler
    : public ICommandHandler<RenderingControl::UpsertSegmentStateCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::UpsertSegmentStateCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment state command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->upsertSegmentState(command.segment))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_STATE_UPSERT_FAILED",
                                          "Segment state update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment state updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RemoveSegmentStateCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentStateCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::RemoveSegmentStateCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment state command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->removeSegmentState(command.segmentKey))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_STATE_REMOVE_FAILED",
                                          "Segment state remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment state removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentRenderModeCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentRenderModeCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentRenderModeCommand& command,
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

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentRenderMode(command.segmentKey, renderMode))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_RENDER_MODE_SET_FAILED",
                                          "Segment render mode update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment render mode updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentPaletteCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentPaletteCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentPaletteCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment palette command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentPalette(command.segmentKey, command.paletteSource,
                                                  toPaletteParameterDtos(command.paletteParameters)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_PALETTE_SET_FAILED",
                                          "Segment palette update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment palette updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentEffectStageCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEffectStageCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentEffectStageCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stage command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentEffectStage(command.segmentKey, command.stageIndex,
                                                      toConfiguredEffectStage(command.effectStage)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGE_SET_FAILED",
                                          "Segment effect stage update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment effect stage updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RemoveSegmentEffectStageCommandHandler
    : public ICommandHandler<RenderingControl::RemoveSegmentEffectStageCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::RemoveSegmentEffectStageCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stage command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->removeSegmentEffectStage(command.segmentKey, command.stageIndex))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGE_REMOVE_FAILED",
                                          "Segment effect stage remove was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment effect stage removed");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentEffectStagesCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEffectStagesCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentEffectStagesCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect stages command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentEffectStages(command.segmentKey, toConfiguredEffectStages(command.effectStages)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_STAGES_SET_FAILED",
                                          "Segment effect stages update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment effect stages updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentDisplayCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentDisplayCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentDisplayCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment display command handler is not initialized");
        }

        const uint32_t stateVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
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

void RenderingControlService::bind(RenderingManager& renderingManager)
{
    renderingManager_ = &renderingManager;

    static OutputsQueryHandler outputsQueryHandler;
    static SegmentsQueryHandler segmentsQueryHandler;
    static RenderStateQueryHandler renderStateQueryHandler;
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

    outputsQueryHandler.bind(&renderingManager);
    segmentsQueryHandler.bind(&renderingManager);
    renderStateQueryHandler.bind(&renderingManager);
    addOutputCommandHandler.bind(&renderingManager);
    removeOutputCommandHandler.bind(&renderingManager);
    addSegmentDefinitionCommandHandler.bind(&renderingManager);
    removeSegmentDefinitionCommandHandler.bind(&renderingManager);
    upsertSegmentStateCommandHandler.bind(&renderingManager);
    removeSegmentStateCommandHandler.bind(&renderingManager);
    setSegmentRenderModeCommandHandler.bind(&renderingManager);
    setSegmentPaletteCommandHandler.bind(&renderingManager);
    setSegmentEffectStageCommandHandler.bind(&renderingManager);
    removeSegmentEffectStageCommandHandler.bind(&renderingManager);
    setSegmentEffectStagesCommandHandler.bind(&renderingManager);
    setSegmentDisplayCommandHandler.bind(&renderingManager);

    outputsQueryHandler_ = &outputsQueryHandler;
    segmentsQueryHandler_ = &segmentsQueryHandler;
    renderStateQueryHandler_ = &renderStateQueryHandler;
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

bool RenderingControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    return commands.registerHandler<RenderingControl::AddOutputCommand>(owner, *addOutputCommandHandler_) &&
           commands.registerHandler<RenderingControl::AddSegmentDefinitionCommand>(owner,
                                                                                   *addSegmentDefinitionCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveOutputCommand>(owner, *removeOutputCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentDefinitionCommand>(
               owner, *removeSegmentDefinitionCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentEffectStageCommand>(
               owner, *removeSegmentEffectStageCommandHandler_) &&
           commands.registerHandler<RenderingControl::RemoveSegmentStateCommand>(owner,
                                                                                 *removeSegmentStateCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentDisplayCommand>(owner,
                                                                                *setSegmentDisplayCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectStageCommand>(owner,
                                                                                    *setSegmentEffectStageCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectStagesCommand>(owner,
                                                                                     *setSegmentEffectStagesCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentPaletteCommand>(owner,
                                                                                *setSegmentPaletteCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentRenderModeCommand>(
               owner, *setSegmentRenderModeCommandHandler_) &&
           commands.registerHandler<RenderingControl::UpsertSegmentStateCommand>(owner,
                                                                                 *upsertSegmentStateCommandHandler_) &&
           queries.registerHandler<RenderingControl::GetOutputsConfigQuery, OutputsConfig>(owner,
                                                                                           *outputsQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetSegmentConfigQuery, SegmentConfig>(owner,
                                                                                           *segmentsQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetRenderStateConfigQuery, RenderStateConfig>(
               owner, *renderStateQueryHandler_);
}

bool RenderingControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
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
           catalog.registerQueryContract<RenderingControl::GetOutputsConfigQuery, OutputsConfig>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetSegmentConfigQuery, SegmentConfig>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetRenderStateConfigQuery, RenderStateConfig>(provider);
}

bool RenderingControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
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
           dispatcher.registerQuery<RenderingControl::GetOutputsConfigQuery, OutputsConfig>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetSegmentConfigQuery, SegmentConfig>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetRenderStateConfigQuery, RenderStateConfig>(provider);
}

} // namespace PicoLED