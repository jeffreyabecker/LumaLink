#include "modules/http/firmware/RenderingController.h"

#include <string>

#include "render/OutputJson.h"

namespace lumalink::module::http
{

namespace
{

[[nodiscard]] bool validateSegmentDefinition(const SegmentDefinitionConfig& segment, std::string& error)
{
    if (segment.key.empty() || segment.title.empty())
    {
        error = "Fields 'segment.segmentKey' and 'segment.title' are required";
        return false;
    }

    for (const SegmentRunConfig& run : segment.runs)
    {
        if (run.outputKey.empty() || run.physicalLength == 0U)
        {
            error = "Each segment run requires 'outputKey' and 'pixelLength'";
            return false;
        }
    }

    return true;
}

} // namespace

RenderingController::RenderingController(const RenderingService& service) : service_(service)
{
}

HandlerResult RenderingController::getOutputCapabilities(HttpRequestContext& context) const
{
    (void)context;
    const RenderingOutputCapabilitiesView capabilities = service_.listOutputCapabilities();
    return jsonResponse<std::vector<OutputCapability>, OutputCapabilitiesSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                               capabilities.capabilities);
}

HandlerResult RenderingController::listOutputs(HttpRequestContext& context) const
{
    (void)context;
    const RenderingOutputsView outputsView = service_.listOutputs();

    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();
    for (const OutputDefinition& output : outputsView.outputs)
    {
        JsonDocument outputDocument = cloneOutputDocument(output);
        responseView.add(outputDocument.as<JsonVariantConst>());
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult RenderingController::getOutput(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto outputKey = routeParam(params, "outputKey");
    if (!outputKey.has_value())
    {
        return problemResponse(outputKey.error().first, outputKey.error().second);
    }

    const RenderingLookupResult<OutputDefinition> output = service_.findOutput(*outputKey);
    if (output.outcome != RenderingLookupOutcome::Ok || output.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested output definition was not found");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), cloneOutputDocument(*output.value));
}

HandlerResult RenderingController::deleteOutput(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto outputKey = routeParam(params, "outputKey");
    if (!outputKey.has_value())
    {
        return problemResponse(outputKey.error().first, outputKey.error().second);
    }

    return serviceMutationResponse(service_.deleteOutput(*outputKey), "Requested output definition was not found",
                                   "Output definition could not be removed by the rendering manager");
}

HandlerResult RenderingController::upsertOutput(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const JsonObjectConst outputJson = body.as<JsonObjectConst>();
    if (outputJson.isNull())
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                               "Output definition body must be a valid object");
    }

    return serviceMutationResponse(service_.upsertOutput(OutputDefinition(std::move(body))),
                                   "Requested output definition was not found",
                                   "Output definition was rejected by the rendering manager");
}

HandlerResult RenderingController::getSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto segmentKey = routeParam(params, "segmentKey");
    if (!segmentKey.has_value())
    {
        return problemResponse(segmentKey.error().first, segmentKey.error().second);
    }

    const RenderingLookupResult<SegmentDefinitionConfig> segment = service_.findSegmentDefinition(*segmentKey);
    if (segment.outcome != RenderingLookupOutcome::Ok || segment.value == nullptr)
    {
        return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                               "Requested segment definition was not found");
    }

    JsonDocument response;
    const auto encoded = lumalink::json::serialize<SegmentDefinitionSpec>(*segment.value, response);
    if (!encoded.has_value())
    {
        return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                               "Segment definition response could not be serialized");
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult RenderingController::deleteSegmentDefinition(HttpRequestContext& context, RouteParameters&& params) const
{
    (void)context;
    const auto segmentKey = routeParam(params, "segmentKey");
    if (!segmentKey.has_value())
    {
        return problemResponse(segmentKey.error().first, segmentKey.error().second);
    }

    return serviceMutationResponse(service_.deleteSegmentDefinition(*segmentKey),
                                   "Requested segment definition was not found",
                                   "Segment definition could not be removed by the rendering manager");
}

HandlerResult RenderingController::upsertSegmentDefinition(HttpRequestContext& context, JsonDocument&& body) const
{
    (void)context;
    const auto request =
        lumalink::json::deserialize<SegmentDefinitionConfig, SegmentDefinitionSpec>(body.as<JsonVariantConst>());
    if (!request.has_value())
    {
        return parserErrorResponse(request.error());
    }

    std::string error;
    if (!validateSegmentDefinition(*request, error))
    {
        return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request", std::move(error));
    }

    return serviceMutationResponse(service_.upsertSegmentDefinition(*request),
                                   "Requested segment definition was not found",
                                   "Segment definition must reference existing outputs, stay within output bounds, "
                                   "avoid overlapping runs, and stay outside the staged render-draft workflow");
}

HandlerResult RenderingController::getSegmentsOverview(HttpRequestContext& context) const
{
    (void)context;
    const RenderingSegmentDefinitionsView definitions = service_.listSegmentDefinitions();

    JsonDocument response;
    JsonArray responseView = response.to<JsonArray>();
    for (const SegmentDefinitionConfig& definition : definitions.definitions)
    {
        JsonObject item = responseView.add<JsonObject>();
        JsonDocument segmentDocument;
        const auto encoded = lumalink::json::serialize<SegmentDefinitionSpec>(definition, segmentDocument);
        if (!encoded.has_value())
        {
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   "Segments overview response could not be serialized");
        }

        item["segment"] = segmentDocument.as<JsonVariantConst>();
        item["active"] = definition.curated;
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

HandlerResult RenderingController::serviceMutationResponse(const RenderingMutationResult& result,
                                                           std::string_view notFoundMessage,
                                                           std::string_view conflictMessage)
{
    switch (result.outcome)
    {
        case RenderingMutationOutcome::Created:
            return mutationResponse("created");
        case RenderingMutationOutcome::Updated:
            return mutationResponse("updated");
        case RenderingMutationOutcome::Deleted:
            return mutationResponse("deleted");
        case RenderingMutationOutcome::InvalidRequest:
            return problemResponse(lumalink::http::core::HttpStatus::BadRequest(), "invalid_request",
                                   std::string(conflictMessage));
        case RenderingMutationOutcome::NotFound:
            return problemResponse(lumalink::http::core::HttpStatus::NotFound(), "not_found",
                                   std::string(notFoundMessage));
        case RenderingMutationOutcome::Conflict:
            return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict",
                                   std::string(conflictMessage));
    }

    return problemResponse(lumalink::http::core::HttpStatus::Conflict(), "conflict", std::string(conflictMessage));
}

bool RenderingController::setup(lumalink::http::server::WebServerConfig& httpConfig,
                                openapi::OpenApiBuilder* accessor) const
{
    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/rendering/output-capabilities",
                                                  WithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                { return getOutputCapabilities(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            "/api/rendering/outputs",
            WithoutParams{[this](HttpRequestContext& context) -> HandlerResult { return listOutputs(context); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return getOutput(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/outputs/:outputKey"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return deleteOutput(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/outputs",
            BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return upsertOutput(context, std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return getSegmentDefinition(context, std::move(params)); }})
        .allowMethods("GET");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>(
            ParameterizedUri("/api/rendering/segment-definitions/:segmentKey"),
            WithParams{[this](HttpRequestContext& context, RouteParameters&& params) -> HandlerResult
                       { return deleteSegmentDefinition(context, std::move(params)); }})
        .allowMethods("DELETE");

    httpConfig
        .on<lumalink::http::handlers::Json>(
            "/api/rendering/segment-definitions",
            BodyWithoutParams{[this](HttpRequestContext& context, JsonDocument&& body) -> HandlerResult
                              { return upsertSegmentDefinition(context, std::move(body)); }})
        .allowMethods("POST");

    httpConfig
        .on<lumalink::http::handlers::GetRequest>("/api/rendering/segments/overview",
                                                  WithoutParams{[this](HttpRequestContext& context) -> HandlerResult
                                                                { return getSegmentsOverview(context); }})
        .allowMethods("GET");

    if (accessor == nullptr)
    {
        return true;
    }

    accessor->addRoute("/api/rendering/output-capabilities",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("getRenderingOutputCapabilities")
                               .summary("List rendering output capabilities")
                               .description(
                                   "Returns output types, config schemas, and resource hints for output editing.")
                               .jsonResponse<OutputCapabilitiesSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                     "Available output capabilities.");
                       });

    accessor->addRoute("/api/rendering/outputs",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("getRenderingOutputs")
                               .summary("List rendering outputs")
                               .description("Returns the configured rendering outputs.")
                               .jsonResponse<OutputDefinitionListSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                       "Configured rendering outputs.");

                           builder.post()
                               .operationId("addRenderingOutput")
                               .summary("Store a rendering output")
                               .description("Creates or updates a rendering output definition.")
                               .jsonRequestBody<OutputDefinitionSpec>()
                               .jsonResponse<MutationOutcomeSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                  "Rendering output was created, updated, or deleted.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                                  "Rendering output request was invalid.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                                  "Rendering output dependency was not found.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                                  "Rendering output could not be persisted.");
                       });

    accessor->addRoute("/api/rendering/outputs/{outputKey}",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.get()
                               .operationId("getRenderingOutput")
                               .summary("Get a rendering output")
                               .description("Returns a configured rendering output by key.")
                               .parameter("outputKey", "path", "string", true, "Rendering output key.")
                               .jsonResponse<OutputDefinitionSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                   "Rendering output definition.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                                  "Rendering output was not found.");

                           builder.del()
                               .operationId("removeRenderingOutput")
                               .summary("Remove a rendering output")
                               .description("Removes a configured rendering output by key.")
                               .parameter("outputKey", "path", "string", true, "Rendering output key.")
                               .jsonResponse<MutationOutcomeSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                                  "Rendering output was created, updated, or deleted.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                                  "Rendering output was not found.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                                  "Rendering output could not be removed.");
                       });

    accessor->addRoute(
        "/api/rendering/segment-definitions/{segmentKey}",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getRenderingSegmentDefinition")
                .summary("Get a segment definition")
                .description("Returns a configured segment definition by key.")
                .parameter("segmentKey", "path", "string", true, "Segment definition key.")
                .jsonResponse<SegmentDefinitionSpec>(lumalink::http::core::HttpStatus::Ok(), "Segment definition.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                   "Segment definition was not found.");

            builder.del()
                .operationId("removeRenderingSegmentDefinition")
                .summary("Remove a segment definition")
                .description("Removes a configured segment definition by key.")
                .parameter("segmentKey", "path", "string", true, "Segment definition key.")
                .jsonResponse<MutationOutcomeSpec>(lumalink::http::core::HttpStatus::Ok(),
                                                   "Segment definition was created, updated, or deleted.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                   "Segment definition was not found.")
                .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                   "Segment definition could not be removed.");
        });

    accessor->addRoute("/api/rendering/segment-definitions",
                       [](openapi::RouteBuilder& builder)
                       {
                           builder.post()
                               .operationId("addRenderingSegmentDefinition")
                               .summary("Store a segment definition")
                               .description("Creates or updates a configured segment definition.")
                               .jsonRequestBody<SegmentDefinitionSpec>()
                               .jsonResponse<MutationOutcomeSpec>(
                                   lumalink::http::core::HttpStatus::Ok(),
                                   "Segment definition was created, updated, or deleted.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::BadRequest(),
                                                                  "Segment definition request was invalid.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::NotFound(),
                                                                  "Segment definition dependency was not found.")
                               .jsonResponse<ProblemResponseSpec>(lumalink::http::core::HttpStatus::Conflict(),
                                                                  "Segment definition could not be persisted.");
                       });

    accessor->addRoute(
        "/api/rendering/segments/overview",
        [](openapi::RouteBuilder& builder)
        {
            builder.get()
                .operationId("getRenderingSegmentsOverview")
                .summary("List segment overview items")
                .description("Returns configured segments with their current active-home visibility state.")
                .jsonResponse<SegmentsOverviewSpec>(lumalink::http::core::HttpStatus::Ok(), "Segment overview items.");
        });

    return true;
}

} // namespace lumalink::module::http