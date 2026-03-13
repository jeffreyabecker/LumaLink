#include "control/services/RenderingControlService.h"

#include "render/RenderPipeline.h"

namespace PicoLED
{

namespace
{

using namespace RenderingControl;

[[nodiscard]] OutputsConfigReadModel buildOutputsReadModel(const RenderingManager& renderingManager)
{
    const ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();

    OutputsConfigReadModel model;
    model.stateVersion = snapshot.stateVersion;
    model.outputGeneration = snapshot.outputGeneration;
    model.outputsConfig = renderingManager.outputsConfig();
    return model;
}

[[nodiscard]] SegmentConfigReadModel buildSegmentReadModel(const RenderingManager& renderingManager)
{
    const ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();

    SegmentConfigReadModel model;
    model.stateVersion = snapshot.stateVersion;
    model.mappingGeneration = snapshot.mappingGeneration;
    model.segmentConfig = renderingManager.segmentConfig();
    return model;
}

[[nodiscard]] RenderStateConfigReadModel buildRenderStateReadModel(const RenderingManager& renderingManager)
{
    const ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();

    RenderStateConfigReadModel model;
    model.stateVersion = snapshot.stateVersion;
    model.renderStateConfig = renderingManager.renderStateConfig();
    return model;
}

[[nodiscard]] AppliedRenderStateReadModel buildAppliedRenderStateReadModel(const RenderPipeline& renderPipeline)
{
    const AppliedRenderStateSnapshot& snapshot = renderPipeline.appliedState();

    AppliedRenderStateReadModel model;
    model.stateVersion = snapshot.appliedStateVersion;
    model.configuredStateVersion = snapshot.configuredStateVersion;
    model.appliedStateVersion = snapshot.appliedStateVersion;
    model.outputGeneration = snapshot.outputGeneration;
    model.mappingGeneration = snapshot.mappingGeneration;
    model.renderedFramesTotal = snapshot.renderedFramesTotal;
    model.lastAppliedChangeMask = static_cast<uint32_t>(snapshot.lastAppliedChangeMask);
    model.lastAppliedChangeClass = static_cast<uint8_t>(snapshot.lastAppliedChangeClass);
    model.segments.reserve(snapshot.segments.size());

    for (const AppliedRenderSegmentState& segment : snapshot.segments)
    {
        AppliedRenderSegmentReadModel segmentModel;
        segmentModel.segmentKey = segment.segmentKey;
        segmentModel.enabled = segment.enabled;
        segmentModel.selectedPaletteId = segment.selectedPaletteId;
        segmentModel.requestedEffectId = segment.effectAssignment.configured.requestedEffectId;
        segmentModel.resolvedEffectId = segment.effectAssignment.resolvedEffectId;
        segmentModel.resolvedSourceModule = segment.effectAssignment.resolvedSourceModule;
        segmentModel.fallbackReason = segment.effectAssignment.fallbackReason;
        segmentModel.requestedEffectAvailable = segment.effectAssignment.requestedEffectAvailable;
        segmentModel.usingFallback = segment.effectAssignment.usingFallback;
        segmentModel.renderedFrames = segment.renderedFrames;
        segmentModel.nextFrameDueAtMs = segment.nextFrameDueAtMs;
        segmentModel.lastAppliedChangeMask = static_cast<uint32_t>(segment.lastAppliedChangeMask);
        segmentModel.lastAppliedChangeClass = static_cast<uint8_t>(segment.lastAppliedChangeClass);
        segmentModel.appliedStateVersion = segment.appliedStateVersion;
        model.segments.push_back(std::move(segmentModel));
    }

    return model;
}

} // namespace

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
            buildOutputsReadModel(*renderingManager_), context.correlationId, "Outputs config snapshot");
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
            buildSegmentReadModel(*renderingManager_), context.correlationId, "Segment config snapshot");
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

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->replaceOutputsConfig(command.outputsConfig))
        {
            return CommandResult::failure(context.correlationId, "OUTPUTS_REPLACE_FAILED",
                                          "Outputs config replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Outputs config replaced");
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
            buildRenderStateReadModel(*renderingManager_), context.correlationId, "Render state snapshot");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::AppliedStateQueryHandler
        : public IQueryHandler<RenderingControl::GetAppliedRenderStateQuery, RenderingControl::AppliedRenderStateReadModel>
{
    public:
        void bind(const RenderPipeline* renderPipeline) { renderPipeline_ = renderPipeline; }

        QueryResult<RenderingControl::AppliedRenderStateReadModel>
        execute(const RenderingControl::GetAppliedRenderStateQuery&, const QueryContext& context) override
        {
                if (renderPipeline_ == nullptr)
                {
                        return QueryResult<RenderingControl::AppliedRenderStateReadModel>::failure(
                                context.correlationId, "RENDERING_QUERY_UNAVAILABLE", "Applied render state query handler is not initialized");
                }

                return QueryResult<RenderingControl::AppliedRenderStateReadModel>::success(
                        buildAppliedRenderStateReadModel(*renderPipeline_), context.correlationId, "Applied render state snapshot");
        }

    private:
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

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->replaceSegmentConfig(command.segmentConfig))
        {
            return CommandResult::failure(context.correlationId, "SEGMENTS_REPLACE_FAILED",
                                          "Segment config replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Segment config replaced");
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

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->replaceRenderStateConfig(command.renderStateConfig))
        {
            return CommandResult::failure(context.correlationId, "RENDER_STATE_REPLACE_FAILED",
                                          "Render state replace was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Render state replaced");
    }

  private:
    RenderingManager* renderingManager_ = nullptr;
};

class RenderingControlService::SetSegmentEnabledCommandHandler
    : public ICommandHandler<RenderingControl::SetSegmentEnabledCommand>
{
  public:
    void bind(RenderingManager* renderingManager) { renderingManager_ = renderingManager; }

    CommandResult execute(const RenderingControl::SetSegmentEnabledCommand& command,
                          const CommandContext& context) override
    {
        if (renderingManager_ == nullptr || !renderingManager_->ready())
        {
            return CommandResult::failure(context.correlationId, "RENDERING_COMMAND_UNAVAILABLE",
                                          "Segment enabled command handler is not initialized");
        }

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->setSegmentEnabled(command.segmentKey, command.enabled))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_ENABLED_SET_FAILED",
                                          "Segment enabled update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Segment enabled updated");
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

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->setSegmentPalette(command.segmentKey, command.paletteId))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_PALETTE_SET_FAILED",
                                          "Segment palette update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Segment palette updated");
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

        const uint32_t previousVersion = renderingManager_->snapshot().stateVersion;
        if (!renderingManager_->setSegmentEffect(command.segmentKey, command.effectId, std::move(effectParameters)))
        {
            return CommandResult::failure(context.correlationId, "SEGMENT_EFFECT_SET_FAILED",
                                          "Segment effect update was rejected");
        }

        return CommandResult::success(context.correlationId, previousVersion,
                                      renderingManager_->snapshot().stateVersion, "Segment effect updated");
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
    static SetSegmentEnabledCommandHandler setSegmentEnabledCommandHandler;
    static SetSegmentPaletteCommandHandler setSegmentPaletteCommandHandler;
    static SetSegmentEffectCommandHandler setSegmentEffectCommandHandler;

    outputsQueryHandler.bind(&renderingManager);
    segmentsQueryHandler.bind(&renderingManager);
    renderStateQueryHandler.bind(&renderingManager);
    appliedStateQueryHandler.bind(&renderPipeline);
    replaceOutputsCommandHandler.bind(&renderingManager);
    replaceSegmentsCommandHandler.bind(&renderingManager);
    replaceRenderStateCommandHandler.bind(&renderingManager);
    setSegmentEnabledCommandHandler.bind(&renderingManager);
    setSegmentPaletteCommandHandler.bind(&renderingManager);
    setSegmentEffectCommandHandler.bind(&renderingManager);

    outputsQueryHandler_ = &outputsQueryHandler;
    segmentsQueryHandler_ = &segmentsQueryHandler;
    renderStateQueryHandler_ = &renderStateQueryHandler;
    appliedStateQueryHandler_ = &appliedStateQueryHandler;
    replaceOutputsCommandHandler_ = &replaceOutputsCommandHandler;
    replaceSegmentsCommandHandler_ = &replaceSegmentsCommandHandler;
    replaceRenderStateCommandHandler_ = &replaceRenderStateCommandHandler;
    setSegmentEnabledCommandHandler_ = &setSegmentEnabledCommandHandler;
    setSegmentPaletteCommandHandler_ = &setSegmentPaletteCommandHandler;
    setSegmentEffectCommandHandler_ = &setSegmentEffectCommandHandler;
}

bool RenderingControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    return commands.registerHandler<RenderingControl::ReplaceOutputsConfigCommand>(owner,
                                                                                   *replaceOutputsCommandHandler_) &&
           commands.registerHandler<RenderingControl::ReplaceRenderStateConfigCommand>(
               owner, *replaceRenderStateCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEnabledCommand>(owner,
                                                                                *setSegmentEnabledCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentPaletteCommand>(owner,
                                                                                *setSegmentPaletteCommandHandler_) &&
           commands.registerHandler<RenderingControl::SetSegmentEffectCommand>(owner,
                                                                               *setSegmentEffectCommandHandler_) &&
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
           catalog.registerCommandContract<RenderingControl::SetSegmentEnabledCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           catalog.registerCommandContract<RenderingControl::SetSegmentEffectCommand>(provider) &&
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
           dispatcher.registerCommand<RenderingControl::SetSegmentEnabledCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentPaletteCommand>(provider) &&
           dispatcher.registerCommand<RenderingControl::SetSegmentEffectCommand>(provider) &&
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