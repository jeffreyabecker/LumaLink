#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"
#include "platform/IHttpServer.h"

namespace PicoLED
{

class HttpRenderingMutationController
{
  public:
    explicit HttpRenderingMutationController(const HttpRenderingMutationService& service);

    [[nodiscard]] lumalink::http::HandlerResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::HandlerResult upsertOutput(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::HandlerResult upsertSegmentDefinition(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult upsertSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::HandlerResult deleteSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::HandlerResult updateSegmentRenderMode(std::string_view segmentKey,
                                                                            JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult updateSegmentEnabled(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult updateSegmentPalette(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult updateSegmentDisplay(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult replaceSegmentEffectStages(std::string_view segmentKey,
                                                                               JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult deleteSegmentEffectStage(std::string_view segmentKey,
                                                                             std::string_view stageIndex) const;
    [[nodiscard]] lumalink::http::HandlerResult
    updateSegmentEffectStage(std::string_view segmentKey, std::string_view stageIndex, JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::HandlerResult applyDraft() const;
    [[nodiscard]] lumalink::http::HandlerResult discardDraft() const;

    [[nodiscard]] bool registerRoutes(HttpServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingMutationService& service_;
};

} // namespace PicoLED