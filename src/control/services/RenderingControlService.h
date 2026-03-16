#pragma once

#include <string_view>

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/rendering/RenderingControlContracts.h"
#include "kernel/RenderingManager.h"

namespace PicoLED
{

class RenderingControlService
{
  public:
    void bind(RenderingManager& renderingManager);

    [[nodiscard]] bool registerHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner);
    [[nodiscard]] bool registerCatalog(ControlCatalogProvider& catalog, std::string_view provider);
    [[nodiscard]] bool registerDispatcher(ControlDispatcher& dispatcher, std::string_view provider);

  private:
    class OutputsQueryHandler;
    class SegmentsQueryHandler;
    class RenderStateQueryHandler;
    class AddOutputCommandHandler;
    class RemoveOutputCommandHandler;
    class AddSegmentDefinitionCommandHandler;
    class RemoveSegmentDefinitionCommandHandler;
    class UpsertSegmentStateCommandHandler;
    class RemoveSegmentStateCommandHandler;
    class SetSegmentRenderModeCommandHandler;
    class SetSegmentPaletteCommandHandler;
    class SetSegmentEffectStageCommandHandler;
    class RemoveSegmentEffectStageCommandHandler;
    class SetSegmentEffectStagesCommandHandler;
    class SetSegmentDisplayCommandHandler;

    [[nodiscard]] static OutputsConfig buildOutputsReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static SegmentConfig buildSegmentReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static RenderStateConfig buildRenderStateReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static uint32_t configuredStateVersion(const RenderingManager& renderingManager);

    RenderingManager* renderingManager_ = nullptr;
    OutputsQueryHandler* outputsQueryHandler_ = nullptr;
    SegmentsQueryHandler* segmentsQueryHandler_ = nullptr;
    RenderStateQueryHandler* renderStateQueryHandler_ = nullptr;
    AddOutputCommandHandler* addOutputCommandHandler_ = nullptr;
    RemoveOutputCommandHandler* removeOutputCommandHandler_ = nullptr;
    AddSegmentDefinitionCommandHandler* addSegmentDefinitionCommandHandler_ = nullptr;
    RemoveSegmentDefinitionCommandHandler* removeSegmentDefinitionCommandHandler_ = nullptr;
    UpsertSegmentStateCommandHandler* upsertSegmentStateCommandHandler_ = nullptr;
    RemoveSegmentStateCommandHandler* removeSegmentStateCommandHandler_ = nullptr;
    SetSegmentRenderModeCommandHandler* setSegmentRenderModeCommandHandler_ = nullptr;
    SetSegmentPaletteCommandHandler* setSegmentPaletteCommandHandler_ = nullptr;
    SetSegmentEffectStageCommandHandler* setSegmentEffectStageCommandHandler_ = nullptr;
    RemoveSegmentEffectStageCommandHandler* removeSegmentEffectStageCommandHandler_ = nullptr;
    SetSegmentEffectStagesCommandHandler* setSegmentEffectStagesCommandHandler_ = nullptr;
    SetSegmentDisplayCommandHandler* setSegmentDisplayCommandHandler_ = nullptr;
};

} // namespace PicoLED