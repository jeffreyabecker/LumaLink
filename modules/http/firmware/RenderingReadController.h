#pragma once

#include <LumaLinkHttp.h>

#include <LumaLinkJson.h>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiAccessor.h"
#include "modules/http/firmware/RenderingServices.h"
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

class RenderingReadController
{
  public:
    explicit RenderingReadController(const RenderingReadService& service);

    [[nodiscard]] HandlerResult getOutputCapabilities(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult listOutputs(HttpRequestContext& context) const;
    [[nodiscard]] HandlerResult getOutput(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const;
    [[nodiscard]] HandlerResult getSegmentsOverview(HttpRequestContext& context) const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(openapi::OpenApiBuilder* accessor) const;

  private:
    const RenderingReadService& service_;
};

} // namespace lumalink::module::http