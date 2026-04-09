#pragma once

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "config/RenderingConfigJsonSpecs.h"
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"
#include "modules/http/firmware/RenderingService.h"
#include "render/OutputJson.h"
namespace lumalink::module::http
{
using OutputDefinitionSpec = lumalink::output_json::OutputDefinitionSpec;
using OutputDefinitionListSpec = lumalink::json::spec::array_of<OutputDefinitionSpec>;

using SegmentsOverviewItemSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", lumalink::SegmentDefinitionConfigSpec>,
                                 lumalink::json::spec::field<"active", lumalink::json::spec::boolean<>>>;

using SegmentsOverviewSpec = lumalink::json::spec::array_of<SegmentsOverviewItemSpec>;

class RenderingController
{
  public:
    explicit RenderingController(const RenderingService& service);

    [[nodiscard]] HandlerResult getOutputCapabilities(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult listOutputs(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getOutput(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult deleteOutput(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult upsertOutput(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult getSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult deleteSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult upsertSegmentDefinition(HttpRequestContext& context, JsonDocument&& body) const;
    [[nodiscard]] HandlerResult getSegmentsOverview(HttpRequestContext& context) const;

    [[nodiscard]] bool setup(lumalink::http::server::WebServerConfig& httpConfig,
                             openapi::OpenApiBuilder* accessor) const;

  private:
    [[nodiscard]] static HandlerResult serviceMutationResponse(const RenderingMutationResult& result,
                                                               std::string_view notFoundMessage,
                                                               std::string_view conflictMessage);

    const RenderingService& service_;
};

} // namespace lumalink::module::http