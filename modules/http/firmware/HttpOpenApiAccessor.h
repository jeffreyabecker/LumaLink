#pragma once

#include <string>
#include <string_view>
#include <ArduinoJson.h>

namespace LumaLink
{

class IHttpOpenApiAccessor
{
  public:
    virtual ~IHttpOpenApiAccessor() = default;

    // Returns a view over the emitted OpenAPI document JSON text.
    // Implementations must ensure the returned view remains valid for the caller's use.
    [[nodiscard]] virtual std::string_view getOpenApiDocument() const noexcept = 0;

    // Register a contributing OpenAPI fragment describing a single path
    // or operation. Implementations may choose how to merge registered
    // fragments into the composed document. Returns true on success.
    virtual bool registerPathContribution(const std::string& path, const std::string& jsonFragment) = 0;

    // Remove a previously-registered contribution for `path`.
    virtual bool unregisterPathContribution(const std::string& path) = 0;

    // Return a composed OpenAPI document that includes the emitted
    // generator document plus any registered contributions. The default
    // implementation may simply return the emitted document until a
    // merging strategy is implemented.
    virtual std::string getComposedOpenApiDocument() const = 0;

    // Register a full route description encoded as an ArduinoJson `JsonDocument`.
    // Implementations should serialize and merge or store the provided document
    // under a route-unique key. Accepts by const-ref to support `StaticJsonDocument`.
    virtual bool registerRoute(const std::string& route, const JsonDocument& doc) = 0;

    // Register a named component (schema, parameter, etc.) encoded as a `JsonDocument`.
    virtual bool registerComponent(const std::string& name, const JsonDocument& doc) = 0;
};

} // namespace LumaLink
