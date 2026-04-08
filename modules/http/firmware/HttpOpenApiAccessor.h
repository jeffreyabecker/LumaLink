#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lumalink::http::openapi
{

class OpenApiBuilder
{
  public:
    OpenApiBuilder();
    ~OpenApiBuilder() = default;

    // Returns a view over the emitted OpenAPI document JSON text.
    // Implementations must ensure the returned view remains valid for the caller's use.
    [[nodiscard]] std::string_view getOpenApiDocument() const noexcept;

    // Register a contributing OpenAPI fragment describing a single path
    // or operation. Implementations may choose how to merge registered
    // fragments into the composed document. Returns true on success.
    bool registerPathContribution(const std::string& path, const std::string& jsonFragment);

    // Remove a previously-registered contribution for `path`.
    bool unregisterPathContribution(const std::string& path);

    // Return a composed OpenAPI document that includes the emitted
    // generator document plus any registered contributions. The default
    // implementation may simply return the emitted document until a
    // merging strategy is implemented.
    [[nodiscard]] std::string getComposedOpenApiDocument() const;

    // Register a full route description encoded as an ArduinoJson `JsonDocument`.
    // Implementations should serialize and merge or store the provided document
    // under a route-unique key. Accepts by const-ref to support `StaticJsonDocument`.
    bool registerRoute(const std::string& route, const JsonDocument& doc);

    // Register a named component (schema, parameter, etc.) encoded as a `JsonDocument`.
    bool registerComponent(const std::string& name, const JsonDocument& doc);

    bool registerSchemaComponents(const JsonDocument& doc) { return registerComponent("schemas", doc); }

    template <typename Spec> bool registerSchemaComponent(const std::string_view componentName)
    {
        JsonDocument doc;
        JsonObject root = doc.to<JsonObject>();
        JsonObject component = root[componentName.data()].to<JsonObject>();
        lumalink::json::generate_schema<Spec>(component);
        return registerSchemaComponents(doc);
    }

  private:
    static bool mergeObjects(JsonObject target, JsonObjectConst source);
    static JsonObject ensureObjectMember(JsonObject parent, const char* key);

    void initializeDocument();
    void refreshSerializedDocument() const;

    JsonDocument document_;
    mutable std::string serializedDocument_;
    mutable bool serializedDocumentDirty_ = true;
};

class OperationBuilder
{
  public:
    explicit OperationBuilder(JsonObject operation) : operation_(operation) {}

    static constexpr const char* OkStatus = "200";
    static constexpr const char* AcceptedStatus = "202";
    static constexpr const char* BadRequestStatus = "400";
    static constexpr const char* NotFoundStatus = "404";
    static constexpr const char* ConflictStatus = "409";

    OperationBuilder& operationId(const std::string_view value)
    {
        operation_["operationId"] = std::string(value);
        return *this;
    }

    OperationBuilder& summary(const std::string_view value)
    {
        operation_["summary"] = std::string(value);
        return *this;
    }

    OperationBuilder& description(const std::string_view value)
    {
        operation_["description"] = std::string(value);
        return *this;
    }

    OperationBuilder& jsonRequestBody(const std::string_view schemaName, const bool required = true)
    {
        JsonObject requestBody = ensureObjectMember(operation_, "requestBody");
        requestBody["required"] = required;

        JsonObject content = ensureObjectMember(requestBody, "content");
        JsonObject mediaType = ensureObjectMember(content, JsonContentType);
        JsonObject schema = ensureObjectMember(mediaType, "schema");
        schema["$ref"] = schemaRef(schemaName);
        return *this;
    }

    OperationBuilder& jsonResponse(const std::string_view statusCode, const std::string_view description,
                                   const std::string_view schemaName)
    {
        JsonObject responses = ensureObjectMember(operation_, "responses");
        JsonObject response = ensureObjectMember(responses, statusCode);
        response["description"] = std::string(description);

        JsonObject content = ensureObjectMember(response, "content");
        JsonObject mediaType = ensureObjectMember(content, JsonContentType);
        JsonObject schema = ensureObjectMember(mediaType, "schema");
        schema["$ref"] = schemaRef(schemaName);
        return *this;
    }

    OperationBuilder& problemResponse(const std::string_view statusCode, const std::string_view description)
    {
        return jsonResponse(statusCode, description, "ProblemResponse");
    }

    OperationBuilder& parameter(const std::string_view name, const std::string_view location,
                                const std::string_view schemaType, const bool required = true,
                                const std::string_view description = {})
    {
        JsonObject parameter = ensureParameter(operation_, name, location);
        parameter["name"] = std::string(name);
        parameter["in"] = std::string(location);
        parameter["required"] = required;
        if (!description.empty())
        {
            parameter["description"] = std::string(description);
        }

        JsonObject schema = ensureObjectMember(parameter, "schema");
        schema["type"] = std::string(schemaType);
        return *this;
    }

    OperationBuilder& okJson(const std::string_view description, const std::string_view schemaName)
    {
        return jsonResponse(OkStatus, description, schemaName);
    }

    OperationBuilder& acceptedJson(const std::string_view description, const std::string_view schemaName)
    {
        return jsonResponse(AcceptedStatus, description, schemaName);
    }

    OperationBuilder& acceptedOutcome(const std::string_view description)
    {
        return acceptedJson(description, "AcceptedOutcome");
    }

    OperationBuilder& badRequestProblem(const std::string_view description)
    {
        return problemResponse(BadRequestStatus, description);
    }

    OperationBuilder& notFoundProblem(const std::string_view description)
    {
        return problemResponse(NotFoundStatus, description);
    }

    OperationBuilder& conflictProblem(const std::string_view description)
    {
        return problemResponse(ConflictStatus, description);
    }

    OperationBuilder& requiredStringPathParameter(const std::string_view name, const std::string_view description = {})
    {
        return parameter(name, "path", "string", true, description);
    }

    OperationBuilder& requiredStringQueryParameter(const std::string_view name, const std::string_view description = {})
    {
        return parameter(name, "query", "string", true, description);
    }

    [[nodiscard]] JsonObject json() const { return operation_; }

  private:
    static constexpr const char* JsonContentType = "application/json";

    [[nodiscard]] static JsonObject ensureObjectMember(JsonObject parent, const char* key)
    {
        return parent[key].is<JsonObject>() ? parent[key].as<JsonObject>() : parent[key].to<JsonObject>();
    }

    [[nodiscard]] static JsonObject ensureObjectMember(JsonObject parent, const std::string_view key)
    {
        const std::string memberKey(key);
        return parent[memberKey.c_str()].is<JsonObject>() ? parent[memberKey.c_str()].as<JsonObject>()
                                                          : parent[memberKey.c_str()].to<JsonObject>();
    }

    [[nodiscard]] static JsonArray ensureArrayMember(JsonObject parent, const char* key)
    {
        return parent[key].is<JsonArray>() ? parent[key].as<JsonArray>() : parent[key].to<JsonArray>();
    }

    [[nodiscard]] static JsonObject ensureParameter(JsonObject operation, const std::string_view name,
                                                    const std::string_view location)
    {
        JsonArray parameters = ensureArrayMember(operation, "parameters");
        for (JsonObject parameter : parameters)
        {
            const char* existingName = parameter["name"] | "";
            const char* existingLocation = parameter["in"] | "";
            if (name == existingName && location == existingLocation)
            {
                return parameter;
            }
        }

        return parameters.add<JsonObject>();
    }

    [[nodiscard]] static std::string schemaRef(const std::string_view schemaName)
    {
        return "#/components/schemas/" + std::string(schemaName);
    }

    JsonObject operation_;
};

class RouteBuilder
{
  public:
    RouteBuilder(OpenApiBuilder& accessor, std::string route)
        : accessor_(accessor), route_(std::move(route)), root_(document_.to<JsonObject>())
    {
    }

    OperationBuilder operation(const std::string_view method)
    {
        OperationBuilder builder(ensureOperation(method));
        for (const SharedParameter& parameter : sharedParameters_)
        {
            builder.parameter(parameter.name, parameter.location, parameter.schemaType, parameter.required,
                              parameter.description);
        }

        return builder;
    }

    RouteBuilder& parameter(const std::string_view name, const std::string_view location,
                            const std::string_view schemaType, const bool required = true,
                            const std::string_view description = {})
    {
        SharedParameter& parameter = upsertSharedParameter(name, location);
        parameter.schemaType = std::string(schemaType);
        parameter.required = required;
        parameter.description = std::string(description);

        applySharedParameter(parameter);
        return *this;
    }

    RouteBuilder& requiredStringPathParameter(const std::string_view name, const std::string_view description = {})
    {
        return parameter(name, "path", "string", true, description);
    }

    RouteBuilder& requiredStringQueryParameter(const std::string_view name, const std::string_view description = {})
    {
        return parameter(name, "query", "string", true, description);
    }

    OperationBuilder get() { return operation("get"); }

    OperationBuilder post() { return operation("post"); }

    OperationBuilder put() { return operation("put"); }

    OperationBuilder del() { return operation("delete"); }

    [[nodiscard]] JsonDocument& document() { return document_; }

    [[nodiscard]] JsonObject root() const { return root_; }

    [[nodiscard]] bool registerRoute() const { return accessor_.registerRoute(route_, document_); }

  private:
    struct SharedParameter
    {
        std::string name;
        std::string location;
        std::string schemaType;
        bool required = true;
        std::string description;
    };

    [[nodiscard]] static JsonObject ensureObjectMember(JsonObject parent, const char* key)
    {
        return parent[key].is<JsonObject>() ? parent[key].as<JsonObject>() : parent[key].to<JsonObject>();
    }

    [[nodiscard]] JsonObject ensureOperation(const std::string_view method)
    {
        const std::string methodName(method);
        return ensureObjectMember(root_, methodName.c_str());
    }

    SharedParameter& upsertSharedParameter(const std::string_view name, const std::string_view location)
    {
        for (SharedParameter& parameter : sharedParameters_)
        {
            if (parameter.name == name && parameter.location == location)
            {
                return parameter;
            }
        }

        sharedParameters_.push_back(SharedParameter{
            .name = std::string(name),
            .location = std::string(location),
        });
        return sharedParameters_.back();
    }

    void applySharedParameter(const SharedParameter& parameter)
    {
        for (JsonPair item : root_)
        {
            if (!item.value().is<JsonObject>())
            {
                continue;
            }

            OperationBuilder(item.value().as<JsonObject>())
                .parameter(parameter.name, parameter.location, parameter.schemaType, parameter.required,
                           parameter.description);
        }
    }

    OpenApiBuilder& accessor_;
    std::string route_;
    JsonDocument document_;
    JsonObject root_;
    std::vector<SharedParameter> sharedParameters_;
};

} // namespace lumalink::http::openapi
