#pragma once

#include <LumaLinkHttp.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"

namespace LumaLink
{

class HttpRenderingMutationController
{
  public:
    explicit HttpRenderingMutationController(const HttpRenderingMutationService& service);

    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertOutput(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertSegmentDefinition(JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult upsertSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteSegmentState(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult updateSegmentRenderMode(std::string_view segmentKey,
                                                                            JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult updateSegmentEnabled(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult updateSegmentPalette(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult updateSegmentDisplay(std::string_view segmentKey,
                                                                         JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult replaceSegmentEffectStages(std::string_view segmentKey,
                                                                               JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult deleteSegmentEffectStage(std::string_view segmentKey,
                                                                             std::string_view stageIndex) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult
    updateSegmentEffectStage(std::string_view segmentKey, std::string_view stageIndex, JsonDocument&& body) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult applyDraft() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult discardDraft() const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(IHttpOpenApiAccessor* accessor) const;

  private:
    const HttpRenderingMutationService& service_;
};

} // namespace LumaLink