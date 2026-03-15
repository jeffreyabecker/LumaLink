#include "control/services/RenderingControlService.h"

#include "render/RenderPipeline.h"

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

} // namespace

OutputsConfigReadModel RenderingControlService::buildOutputsReadModel(const RenderingManager& renderingManager)
{
    OutputsConfigReadModel model;
    model.stateVersion = renderingManager.stateVersion();
    model.outputGeneration = renderingManager.outputGeneration();
    model.outputsConfig = renderingManager.configuredOutputs();
    return model;
}

SegmentConfigReadModel RenderingControlService::buildSegmentReadModel(const RenderingManager& renderingManager)
{
    SegmentConfigReadModel model;
    model.stateVersion = renderingManager.stateVersion();
    model.mappingGeneration = renderingManager.mappingGeneration();
    model.segmentConfig = renderingManager.configuredSegments();
    return model;
}

RenderStateConfigReadModel RenderingControlService::buildRenderStateReadModel(const RenderingManager& renderingManager)
{
    RenderStateConfigReadModel model;
    model.stateVersion = renderingManager.stateVersion();
    model.renderStateConfig = renderingManager.configuredRenderState();
    return model;
}

AppliedRenderStateReadModel
RenderingControlService::buildAppliedRenderStateReadModel(const RenderingManager& renderingManager,
                                                          const RenderPipeline& renderPipeline)
{
    const std::map<std::string, RenderSegmentState>& runtimeSegments = renderPipeline.runtimeSegments();

    AppliedRenderStateReadModel model;
    model.configuredStateVersion = renderingManager.stateVersion();
    model.outputGeneration = renderingManager.outputGeneration();
    model.mappingGeneration = renderingManager.mappingGeneration();
    model.segments.reserve(runtimeSegments.size());

    for (const auto& [segmentKey, runtimeSegment] : runtimeSegments)
    {
        (void)segmentKey;

        AppliedRenderSegmentReadModel segmentModel;
        segmentModel.segmentKey = runtimeSegment.segmentKey;
        segmentModel.renderMode = std::string(toString(runtimeSegment.renderMode));
        segmentModel.renderedFrames = runtimeSegment.renderedFrames;
        segmentModel.nextFrameDueAtMs = runtimeSegment.nextFrameDueAtMs;
        segmentModel.appliedStateVersion = runtimeSegment.appliedStateVersion;
        model.renderedFramesTotal += runtimeSegment.renderedFrames;
        model.appliedStateVersion = std::max(model.appliedStateVersion, runtimeSegment.appliedStateVersion);
        model.segments.push_back(std::move(segmentModel));
    }

    model.stateVersion = model.appliedStateVersion;

    return model;
}

uint32_t RenderingControlService::configuredStateVersion(const RenderingManager& renderingManager)
{
    return renderingManager.stateVersion();
}

class RenderingControlService::OutputsQueryHandler
    : public IQueryHandler<RenderingControl::GetOutputsConfigQuery, RenderingControl::OutputsConfigReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::OutputsConfigReadModel> execute(const RenderingControl::GetOutputsConfigQuery&,
                                                                  const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::OutputsConfigReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Outputs query handler is not initialized");
        }

        return QueryResult<RenderingControl::OutputsConfigReadModel>::success(
            RenderingControlService::buildOutputsReadModel(*renderingManager_), context.correlationId,
            "Outputs config snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SegmentsQueryHandler
    : public IQueryHandler<RenderingControl::GetSegmentConfigQuery, RenderingControl::SegmentConfigReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::SegmentConfigReadModel> execute(const RenderingControl::GetSegmentConfigQuery&,
                                                                  const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::SegmentConfigReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Segment query handler is not initialized");
        }

        return QueryResult<RenderingControl::SegmentConfigReadModel>::success(
            RenderingControlService::buildSegmentReadModel(*renderingManager_), context.correlationId,
            "Segment config snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::ReplaceOutputsCommandHandler
    : public ICommandHandler<RenderingControl::ReplaceOutputsConfigCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::ReplaceOutputsConfigCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Outputs command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->replaceOutputsConfig(command.outputsConfig))
        {
            return CommandResult::failure(context.correlationId, "OUTPUTS_REPLACE_FAILED",
                                          "Outputs config replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Outputs config replaced");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::RenderStateQueryHandler
    : public IQueryHandler<RenderingControl::GetRenderStateConfigQuery, RenderingControl::RenderStateConfigReadModel>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    QueryResult<RenderingControl::RenderStateConfigReadModel>
    execute(const RenderingControl::GetRenderStateConfigQuery&, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return QueryResult<RenderingControl::RenderStateConfigReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Render state query handler is not initialized");
        }

        return QueryResult<RenderingControl::RenderStateConfigReadModel>::success(
            RenderingControlService::buildRenderStateReadModel(*renderingManager_), context.correlationId,
            "Render state snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::AppliedStateQueryHandler
    : public IQueryHandler<RenderingControl::GetAppliedRenderStateQuery, RenderingControl::AppliedRenderStateReadModel>
{
  public:
    void bind(RenderingManager* renderingManager, const RenderPipeline* renderPipeline)
    {
        renderingManager_ = renderingManager;
        renderPipeline_ = renderPipeline;
    }

    QueryResult<RenderingControl::AppliedRenderStateReadModel>
    execute(const RenderingControl::GetAppliedRenderStateQuery&, const QueryContext& context) override
    {
        if (renderingManager_ == nullptr || renderPipeline_ == nullptr)
        {
            return QueryResult<RenderingControl::AppliedRenderStateReadModel>::failure(
                context.correlationId, "RENDERING_QUERY_UNAVAILABLE",
                "Applied render state query handler is not initialized");
        }

        return QueryResult<RenderingControl::AppliedRenderStateReadModel>::success(
            RenderingControlService::buildAppliedRenderStateReadModel(*renderingManager_, *renderPipeline_),
            context.correlationId, "Applied render state snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
    const RenderPipeline* renderPipeline_ = nullptr;
};

class RenderingControlService::ReplaceSegmentsCommandHandler
    : public ICommandHandler<RenderingControl::ReplaceSegmentConfigCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::ReplaceSegmentConfigCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->replaceSegmentConfig(command.segmentConfig))
        {
            return CommandResult::failure(context.correlationId, "SEGMENTS_REPLACE_FAILED",
                                          "Segment config replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment config replaced");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::ReplaceRenderStateCommandHandler
    : public ICommandHandler<RenderingControl::ReplaceRenderStateConfigCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::ReplaceRenderStateConfigCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Render state command handler is not initialized");
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->replaceRenderStateConfig(command.renderStateConfig))
        {
            return CommandResult::failure(context.correlationId, "RENDER_STATE_REPLACE_FAILED",
                                          "Render state replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Render state replaced");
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

class RenderingControlService::SetSegmentEffectCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEffectCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentEffectCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment effect command handler is not initialized");
        }

        std::vector<RenderEffectParameterDto> effectParameters;
        effectParameters.reserve(command.effectParameters.size());
        for (const RenderEffectParameterConfig& parameter : command.effectParameters)
        {
            effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentEffect(command.segmentKey, command.effectId, std::move(effectParameters)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_SET_FAILED",
                                          "Segment effect update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment effect updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::ReplaceSegmentEffectStagesCommandHandler
        : public ICommandHandler<RenderingControl::ReplaceSegmentEffectStagesCommand>
{
    public:
        void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

        CommandResult execute(const RenderingControl::ReplaceSegmentEffectStagesCommand& command,
                                                    const CommandContext& context) override
        {
                if (renderingManager_ == nullptr || !renderingManager_->ready())
                {
                        return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                                                                    "Segment effects command handler is not initialized");
                }

                std::vector<ConfiguredRenderEffectStage> effectStages;
                effectStages.reserve(command.effectStages.size());
                for (const RenderEffectStageConfig& stageConfig : command.effectStages)
                {
                        ConfiguredRenderEffectStage stage;
                        stage.requestedEffectId = stageConfig.effectId;
                        stage.enabled = stageConfig.enabled;
                        stage.parameterValues.reserve(stageConfig.parameters.size());
                        for (const RenderEffectParameterConfig& parameter : stageConfig.parameters)
                        {
                                stage.parameterValues.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
                        }

                        effectStages.push_back(std::move(stage));
                }

                const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
                if (!renderingManager_->setSegmentEffectStages(command.segmentKey, std::move(effectStages)))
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

class RenderingControlService::SetSegmentOverlayCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentOverlayCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentOverlayCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment overlay command handler is not initialized");
        }

        std::vector<RenderEffectParameterDto> overlayParameters;
        overlayParameters.reserve(command.overlayParameters.size());
        for (const RenderEffectParameterConfig& parameter : command.overlayParameters)
        {
            overlayParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
        }

        const uint32_t previousVersion = RenderingControlService::configuredStateVersion(*renderingManager_);
        if (!renderingManager_->setSegmentOverlay(command.segmentKey, command.overlayId, std::move(overlayParameters)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_OVERLAY_SET_FAILED",
                                          "Segment overlay update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      RenderingControlService::configuredStateVersion(*renderingManager_),
                                      "Segment overlay updated");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

void RenderingControlService::bind(RenderingManager& renderingManager, const RenderPipeline& renderPipeline)
{
    renderingManager_ = &renderingManager;
    renderPipeline_ = &renderPipeline;

    static OutputsQueryHandler outputsQueryHandler;
    static SegmentsQueryHandler segmentsQueryHandler;
    static RenderStateQueryHandler renderStateQueryHandler;
    static AppliedStateQueryHandler appliedStateQueryHandler;
    static ReplaceOutputsCommandHandler replaceOutputsCommandHandler;
    static ReplaceSegmentsCommandHandler replaceSegmentsCommandHandler;
    static ReplaceRenderStateCommandHandler replaceRenderStateCommandHandler;
    static SetSegmentRenderModeCommandHandler setSegmentRenderModeCommandHandler;
    static SetSegmentPaletteCommandHandler setSegmentPaletteCommandHandler;
    static SetSegmentEffectCommandHandler setSegmentEffectCommandHandler;
    static ReplaceSegmentEffectStagesCommandHandler replaceSegmentEffectStagesCommandHandler;
    static SetSegmentOverlayCommandHandler setSegmentOverlayCommandHandler;
    static SetSegmentDisplayCommandHandler setSegmentDisplayCommandHandler;

    outputsQueryHandler.bind(&renderingManager);
    segmentsQueryHandler.bind(&renderingManager);
    renderStateQueryHandler.bind(&renderingManager);
    appliedStateQueryHandler.bind(&renderingManager, &renderPipeline);
    replaceOutputsCommandHandler.bind(&renderingManager);
    replaceSegmentsCommandHandler.bind(&renderingManager);
    replaceRenderStateCommandHandler.bind(&renderingManager);
    setSegmentRenderModeCommandHandler.bind(&renderingManager);
    setSegmentPaletteCommandHandler.bind(&renderingManager);
    setSegmentEffectCommandHandler.bind(&renderingManager);
    replaceSegmentEffectStagesCommandHandler.bind(&renderingManager);
    setSegmentOverlayCommandHandler.bind(&renderingManager);
    setSegmentDisplayCommandHandler.bind(&renderingManager);

    outputsQueryHandler_ = &outputsQueryHandler;
    segmentsQueryHandler_ = &segmentsQueryHandler;
    renderStateQueryHandler_ = &renderStateQueryHandler;
    appliedStateQueryHandler_ = &appliedStateQueryHandler;
    replaceOutputsCommandHandler_ = &replaceOutputsCommandHandler;
    replaceSegmentsCommandHandler_ = &replaceSegmentsCommandHandler;
    replaceRenderStateCommandHandler_ = &replaceRenderStateCommandHandler;
    setSegmentRenderModeCommandHandler_ = &setSegmentRenderModeCommandHandler;
    setSegmentPaletteCommandHandler_ = &setSegmentPaletteCommandHandler;
    setSegmentEffectCommandHandler_ = &setSegmentEffectCommandHandler;
    replaceSegmentEffectStagesCommandHandler_ = &replaceSegmentEffectStagesCommandHandler;
    setSegmentOverlayCommandHandler_ = &setSegmentOverlayCommandHandler;
    setSegmentDisplayCommandHandler_ = &setSegmentDisplayCommandHandler;
}

bool RenderingControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    return commands.registerHandler<RenderingControl::ReplaceOutputsConfigCommand>(owner,
                                                                                   *replaceOutputsCommandHandler_) &&
           commands.registerHandler<RenderingControl::ReplaceRenderStateConfigCommand>(
               owner, *replaceRenderStateCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentRenderModeCommand>(
               owner, *setSegmentRenderModeCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentPaletteCommand>(owner,
                                                                                *setSegmentPaletteCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectCommand>(owner,
                                                                               *setSegmentEffectCommandHandler_) &&
           commands.registerHandler<RenderingControl::ReplaceSegmentEffectStagesCommand>(
               owner, *replaceSegmentEffectStagesCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentOverlayCommand>(owner,
                                                                                *setSegmentOverlayCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentDisplayCommand>(owner,
                                                                                *setSegmentDisplayCommandHandler_) &&
           commands.registerHandler<RenderingControl::ReplaceSegmentConfigCommand>(owner,
                                                                                   *replaceSegmentsCommandHandler_) &&
           queries.registerHandler<RenderingControl::GetOutputsConfigQuery, RenderingControl::OutputsConfigReadModel>(
               owner, *outputsQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetSegmentConfigQuery, RenderingControl::SegmentConfigReadModel>(
               owner, *segmentsQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetRenderStateConfigQuery,
                                   RenderingControl::RenderStateConfigReadModel>(owner, *renderStateQueryHandler_) &&
           queries.registerHandler<RenderingControl::GetAppliedRenderStateQuery,
                                   RenderingControl::AppliedRenderStateReadModel>(owner, *appliedStateQueryHandler_);
}

bool RenderingControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
{
    return catalog.registerCommandContract<RenderingControl::ReplaceOutputsConfigCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::ReplaceRenderStateConfigCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentRenderModeCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentEffectCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::ReplaceSegmentEffectStagesCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentOverlayCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentDisplayCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::ReplaceSegmentConfigCommand>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetOutputsConfigQuery,
                                         RenderingControl::OutputsConfigReadModel>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetSegmentConfigQuery,
                                         RenderingControl::SegmentConfigReadModel>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetRenderStateConfigQuery,
                                         RenderingControl::RenderStateConfigReadModel>(provider) &&
           catalog.registerQueryContract<RenderingControl::GetAppliedRenderStateQuery,
                                         RenderingControl::AppliedRenderStateReadModel>(provider);
}

bool RenderingControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
{
    return dispatcher.registerCommand<RenderingControl::ReplaceOutputsConfigCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::ReplaceRenderStateConfigCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentRenderModeCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentEffectCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::ReplaceSegmentEffectStagesCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentOverlayCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentDisplayCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::ReplaceSegmentConfigCommand>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetOutputsConfigQuery, RenderingControl::OutputsConfigReadModel>(
               provider) &&
           dispatcher.registerQuery<RenderingControl::GetSegmentConfigQuery, RenderingControl::SegmentConfigReadModel>(
               provider) &&
           dispatcher.registerQuery<RenderingControl::GetRenderStateConfigQuery,
                                    RenderingControl::RenderStateConfigReadModel>(provider) &&
           dispatcher.registerQuery<RenderingControl::GetAppliedRenderStateQuery,
                                    RenderingControl::AppliedRenderStateReadModel>(provider);
}

} // namespace PicoLED