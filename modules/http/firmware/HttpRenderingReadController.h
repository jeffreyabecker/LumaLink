#pragma once

#include <LumaLinkHttp.h>

#include <LumaLinkJson.h>

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include "modules/http/firmware/HttpRenderingServices.h"
#include "modules/outputs/firmware/OutputConfigJsonSpecs.h"

namespace lumalink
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

class HttpRenderingReadController
{
  public:
    explicit HttpRenderingReadController(const HttpRenderingReadService& service);

    [[nodiscard]] lumalink::http::handlers::HandlerResult getOutputCapabilities() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult listOutputs() const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getOutput(std::string_view outputKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getSegmentDefinition(std::string_view segmentKey) const;
    [[nodiscard]] lumalink::http::handlers::HandlerResult getSegmentsOverview() const;

    [[nodiscard]] bool registerRoutes(lumalink::http::server::WebServerConfig& httpConfig);
    [[nodiscard]] bool registerOpenApi(http::openapi::ModuleOpenApiBuilder* accessor) const;

  private:
    const HttpRenderingReadService& service_;
};

} // namespace lumalink