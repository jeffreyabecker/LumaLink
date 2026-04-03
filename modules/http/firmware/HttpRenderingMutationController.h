#pragma once

#include "modules/http/firmware/HttpRenderingServices.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpRenderingMutationController
{
  public:
    explicit HttpRenderingMutationController(const HttpRenderingMutationService& service);

    [[nodiscard]] HttpServerAdvanced::HandlerResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult upsertOutput(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult upsertSegmentDefinition(JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult upsertSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult deleteSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult updateSegmentRenderMode(std::string_view segmentKey,
                                                                           JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult updateSegmentEnabled(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult updateSegmentPalette(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult updateSegmentDisplay(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult replaceSegmentEffectStages(std::string_view segmentKey,
                                                                               JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult deleteSegmentEffectStage(std::string_view segmentKey,
                                                                             std::string_view stageIndex) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult updateSegmentEffectStage(std::string_view segmentKey,
                                                                             std::string_view stageIndex,
                                                                             JsonDocument&& body) const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult applyDraft() const;
    [[nodiscard]] HttpServerAdvanced::HandlerResult discardDraft() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingMutationService& service_;
};

} // namespace PicoLED