#pragma once

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"
#include "modules/http/firmware/RenderingService.h"
#include "modules/outputs/firmware/OutputConfigJsonSpecs.h"

namespace lumalink::module::http
{

using OutputDefinitionSpec = output_config_json::OutputConfigUnionSpec;
using OutputDefinitionListSpec = lumalink::json::spec::array_of<OutputDefinitionSpec>;

using SegmentRunSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"outputKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"pixelStart", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"pixelLength", lumalink::json::spec::integer<>>>;

using SegmentDefinitionSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"title", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"segmentKey", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
                                 lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunSpec>>>;

using SegmentsOverviewItemSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"segment", SegmentDefinitionSpec>,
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