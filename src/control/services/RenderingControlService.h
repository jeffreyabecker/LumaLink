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
    class SetSegmentEnabledCommandHandler;
    class SetSegmentPaletteCommandHandler;
    class SetSegmentEffectCommandHandler;

    RenderingManager* renderingManager_ = nullptr;
    const RenderPipeline* renderPipeline_ = nullptr;
    OutputsQueryHandler* outputsQueryHandler_ = nullptr;
    SegmentsQueryHandler* segmentsQueryHandler_ = nullptr;
    RenderStateQueryHandler* renderStateQueryHandler_ = nullptr;
    AppliedStateQueryHandler* appliedStateQueryHandler_ = nullptr;
    ReplaceOutputsCommandHandler* replaceOutputsCommandHandler_ = nullptr;
    ReplaceSegmentsCommandHandler* replaceSegmentsCommandHandler_ = nullptr;
    ReplaceRenderStateCommandHandler* replaceRenderStateCommandHandler_ = nullptr;
    SetSegmentEnabledCommandHandler* setSegmentEnabledCommandHandler_ = nullptr;
    SetSegmentPaletteCommandHandler* setSegmentPaletteCommandHandler_ = nullptr;
    SetSegmentEffectCommandHandler* setSegmentEffectCommandHandler_ = nullptr;
};

} // namespace PicoLED