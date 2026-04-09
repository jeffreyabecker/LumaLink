#pragma once

#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/OpenApiBuilder.h"
#include "modules/http/firmware/RenderingService.h"
namespace lumalink::module::http
{

using OutputTimingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"tah", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tal", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbh", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"tbl", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"rst", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cad", lumalink::json::spec::integer<>>>;

using OutputChannelPinsSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"r", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"g", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"b", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"w", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"c", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

using OutputDefinitionSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"ttl", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"tp", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"drv", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"len", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"rev", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"inv", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"igm", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"gam", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"awl", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"ord", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"pcm", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"tim", lumalink::json::spec::optional<OutputTimingSpec>>,
    lumalink::json::spec::field<"idh", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"pin", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<
        "pins", lumalink::json::spec::optional<lumalink::json::spec::array_of<lumalink::json::spec::integer<>>>>,
    lumalink::json::spec::field<"pio", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"freq", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"prov", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"chan", lumalink::json::spec::optional<OutputChannelPinsSpec>>,
    lumalink::json::spec::field<"px", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>>;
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