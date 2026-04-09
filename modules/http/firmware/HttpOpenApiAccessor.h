#pragma once

#include <ArduinoJson.h>
#include <LumaLinkHttp.h>
#include <LumaLinkJson.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/http/firmware/HttpCommon.h"

namespace lumalink::http::openapi
{

class ModuleOperationBuilder : public OperationBuilder
{
  public:
    using OperationBuilder::OperationBuilder;

    ModuleOperationBuilder& operationId(const std::string_view value)
    {
        OperationBuilder::operationId(value);
        return *this;
    }

    ModuleOperationBuilder& summary(const std::string_view value)
    {
        OperationBuilder::summary(value);
        return *this;
    }

    ModuleOperationBuilder& description(const std::string_view value)
    {
        OperationBuilder::description(value);
        return *this;
    }

    ModuleOperationBuilder& parameter(const std::string_view name, const std::string_view location,
                                      const std::string_view schemaType, const bool required = true,
                                      const std::string_view description = {})
    {
        OperationBuilder::parameter(name, location, schemaType, required, description);
        return *this;
    }

    template <typename Spec> ModuleOperationBuilder& jsonRequestBody(bool required = true)
    {
        JsonDocument doc;
        JsonObject schema = doc.to<JsonObject>();
        lumalink::json::generate_schema<Spec>(schema);
        OperationBuilder::jsonRequestBody(schema, required);
        return *this;
    }

    template <typename Spec>
    ModuleOperationBuilder& jsonResponse(const lumalink::http::core::HttpStatus& statusCode,
                                         const std::string_view description = "")
    {
        JsonDocument doc;
        JsonObject schema = doc.to<JsonObject>();
        lumalink::json::generate_schema<Spec>(schema);
        OperationBuilder::jsonResponse(statusCode, description, schema);
        return *this;
    }

    ModuleOperationBuilder&
    internalServerErrorResponse(std::string_view description = "An internal server error occurred")
    {
        return jsonResponse<lumalink::ProblemResponseSpec>(lumalink::http::core::HttpStatus::InternalServerError(),
                                                           description);
    }
};

class ModuleRouteBuilder : public RouteBuilderT<ModuleOperationBuilder>
{
  public:
    using RouteBuilderT<ModuleOperationBuilder>::RouteBuilderT;

    ModuleOperationBuilder addOperation(const std::string_view method) { return this->operation(method); }

    template <typename TConfigure>
    ModuleRouteBuilder& addOperation(const std::string_view method, TConfigure&& configure)
    {
        ModuleOperationBuilder operation = this->operation(method);
        std::forward<TConfigure>(configure)(operation);
        return *this;
    }
};

class ModuleOpenApiBuilder : public OpenApiBuilder
{
  public:
    template <typename Spec> bool registerSchemaComponent(const std::string_view componentName)
    {
        JsonDocument doc;
        JsonObject root = doc.to<JsonObject>();
        JsonObject component = root[componentName.data()].to<JsonObject>();
        lumalink::json::generate_schema<Spec>(component);
        return registerSchemaComponents(root);
    }

    bool addRoute(const std::string& path, std::function<void(ModuleRouteBuilder&)> configure)
    {
        ModuleRouteBuilder builder(path);
        configure(builder);
        return registerRoute(path, builder.root());
    }
};

} // namespace lumalink::http::openapi
