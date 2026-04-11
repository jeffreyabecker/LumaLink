#pragma once

#include <ArduinoJson.h>
#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/http/firmware/Common.h"

namespace lumalink::module::http::openapi
{

class OperationBuilder : public lumalink::http::openapi::OperationBuilder
{
  public:
    using lumalink::http::openapi::OperationBuilder::OperationBuilder;

    OperationBuilder& operationId(const std::string_view value)
    {
        lumalink::http::openapi::OperationBuilder::operationId(value);
        return *this;
    }

    OperationBuilder& summary(const std::string_view value)
    {
        lumalink::http::openapi::OperationBuilder::summary(value);
        return *this;
    }

    OperationBuilder& description(const std::string_view value)
    {
        lumalink::http::openapi::OperationBuilder::description(value);
        return *this;
    }

    OperationBuilder& parameter(const std::string_view name, const std::string_view location,
                                const std::string_view schemaType, const bool required = true,
                                const std::string_view description = {})
    {
        lumalink::http::openapi::OperationBuilder::parameter(name, location, schemaType, required, description);
        return *this;
    }

    template <typename Spec> OperationBuilder& jsonRequestBody(bool required = true)
    {
        JsonDocument doc;
        JsonObject schema = doc.to<JsonObject>();
        lumalink::json::generate_schema<Spec>(schema);
        lumalink::http::openapi::OperationBuilder::jsonRequestBody(schema, required);
        return *this;
    }

    OperationBuilder& jsonComponentRequestBody(const std::string_view componentName, bool required = true)
    {
        lumalink::http::openapi::OperationBuilder::jsonRequestBody(componentName, required);
        return *this;
    }

    template <typename Spec>
    OperationBuilder& jsonResponse(const HttpStatus& statusCode, const std::string_view description = "")
    {
        JsonDocument doc;
        JsonObject schema = doc.to<JsonObject>();
        lumalink::json::generate_schema<Spec>(schema);
        lumalink::http::openapi::OperationBuilder::jsonResponse(statusCode, description, schema);
        return *this;
    }

    OperationBuilder& jsonComponentResponse(const HttpStatus& statusCode, const std::string_view componentName,
                                            const std::string_view description)
    {
        JsonDocument doc;
        JsonObject schema = doc.to<JsonObject>();
        schema["$ref"] = std::string{"#/components/schemas/"} + std::string{componentName};
        lumalink::http::openapi::OperationBuilder::jsonResponse(statusCode, description, schema);
        return *this;
    }

    OperationBuilder& internalServerErrorResponse(std::string_view description = "An internal server error occurred")
    {
        return jsonResponse<ProblemResponseSpec>(HttpStatus::InternalServerError(), description);
    }
};

class RouteBuilder : public lumalink::http::openapi::RouteBuilderT<OperationBuilder>
{
  public:
    using lumalink::http::openapi::RouteBuilderT<OperationBuilder>::RouteBuilderT;

    OperationBuilder addOperation(const std::string_view method) { return this->operation(method); }

    template <typename TConfigure> RouteBuilder& addOperation(const std::string_view method, TConfigure&& configure)
    {
        OperationBuilder operation = this->operation(method);
        std::forward<TConfigure>(configure)(operation);
        return *this;
    }
};

class OpenApiBuilder : public lumalink::http::openapi::OpenApiBuilder
{
  public:
    template <typename Spec> bool registerSchemaComponent(const std::string_view componentName)
    {
        JsonDocument doc;
        JsonObject root = doc.to<JsonObject>();
        JsonObject component = root[componentName.data()].to<JsonObject>();
        const auto generated = lumalink::json::generate_schema<Spec>(component);
        if (!generated.has_value())
        {
            return false;
        }
        return registerSchemaComponents(root);
    }

    bool addRoute(const std::string& path, std::function<void(RouteBuilder&)> configure)
    {
        RouteBuilder builder(path);
        configure(builder);
        return registerRoute(path, builder.root());
    }
};

} // namespace lumalink::module::http::openapi
