#pragma once

// Transitional compatibility shim.
// Exposes the HttpServerAdvanced and httpadv::v1 namespace aliases over canonical lumalink::http types.
// Replace usages with lumalink::http::* types directly and remove this header when migration is complete.

#include <lumalink/http/LumaLinkHttp.h>

// Transition namespace: lumalink::http::* maps to lumalink::http types
namespace HttpServerAdvanced
{
using HandlerResult = lumalink::http::handlers::HandlerResult;
using HttpStatus = lumalink::http::core::HttpStatus;
using JsonResponse = lumalink::http::response::JsonResponse;
using StringResponse = lumalink::http::response::StringResponse;
using GetRequest = lumalink::http::handlers::GetRequest;
using Json = lumalink::http::handlers::Json;
} // namespace HttpServerAdvanced

// Transition namespace: lumalink::http::* maps to lumalink::http types
namespace lumalink::http::core
{
using HttpRequestContext = lumalink::http::core::HttpRequestContext;
}
namespace lumalink::http::routing
{
using ParameterizedUri = lumalink::http::routing::ParameterizedUri;
}
namespace lumalink::http::handlers
{
using RouteParameters = lumalink::http::handlers::RouteParameters;
}