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

class RenderPipeline;

class RenderingControlService
{
  public:
    void bind(RenderingManager& renderingManager, const RenderPipeline& renderPipeline);

    [[nodiscard]] bool registerHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner);
    [[nodiscard]] bool registerCatalog(ControlCatalogProvider& catalog, std::string_view provider);
    [[nodiscard]] bool registerDispatcher(ControlDispatcher& dispatcher, std::string_view provider);

  private:
    class OutputsQueryHandler;
    class SegmentsQueryHandler;
    class RenderStateQueryHandler;
    class AppliedStateQueryHandler;
    class ReplaceOutputsCommandHandler;
    class ReplaceSegmentsCommandHandler;
    class ReplaceRenderStateCommandHandler;
    class SetSegmentRenderModeCommandHandler;
    class SetSegmentPaletteCommandHandler;
    class SetSegmentEffectCommandHandler;
    class ReplaceSegmentEffectStagesCommandHandler;
    class SetSegmentOverlayCommandHandler;
    class SetSegmentDisplayCommandHandler;

    [[nodiscard]] static RenderingControl::OutputsConfigReadModel
    buildOutputsReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static RenderingControl::SegmentConfigReadModel
    buildSegmentReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static RenderingControl::RenderStateConfigReadModel
    buildRenderStateReadModel(const RenderingManager& renderingManager);
    [[nodiscard]] static RenderingControl::AppliedRenderStateReadModel
    buildAppliedRenderStateReadModel(const RenderingManager& renderingManager, const RenderPipeline& renderPipeline);
    [[nodiscard]] static uint32_t configuredStateVersion(const RenderingManager& renderingManager);

    RenderingManager* renderingManager_ = nullptr;
    const RenderPipeline* renderPipeline_ = nullptr;
    OutputsQueryHandler* outputsQueryHandler_ = nullptr;
    SegmentsQueryHandler* segmentsQueryHandler_ = nullptr;
    RenderStateQueryHandler* renderStateQueryHandler_ = nullptr;
    AppliedStateQueryHandler* appliedStateQueryHandler_ = nullptr;
    ReplaceOutputsCommandHandler* replaceOutputsCommandHandler_ = nullptr;
    ReplaceSegmentsCommandHandler* replaceSegmentsCommandHandler_ = nullptr;
    ReplaceRenderStateCommandHandler* replaceRenderStateCommandHandler_ = nullptr;
    SetSegmentRenderModeCommandHandler* setSegmentRenderModeCommandHandler_ = nullptr;
    SetSegmentPaletteCommandHandler* setSegmentPaletteCommandHandler_ = nullptr;
    SetSegmentEffectCommandHandler* setSegmentEffectCommandHandler_ = nullptr;
    ReplaceSegmentEffectStagesCommandHandler* replaceSegmentEffectStagesCommandHandler_ = nullptr;
    SetSegmentOverlayCommandHandler* setSegmentOverlayCommandHandler_ = nullptr;
    SetSegmentDisplayCommandHandler* setSegmentDisplayCommandHandler_ = nullptr;
};

} // namespace PicoLED