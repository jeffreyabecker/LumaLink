#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include <string>
#include <ArduinoJson.h>

namespace PicoLED
{

std::string_view HttpOpenApiAccessorImpl::getOpenApiDocument() const noexcept
{
    // No generated header available after generator removal; return empty base document.
    static constexpr const char* BaseOpenApi = "{}";
    return std::string_view{BaseOpenApi};
}

bool HttpOpenApiAccessorImpl::registerPathContribution(const std::string& path, const std::string& jsonFragment)
{
    std::lock_guard<std::mutex> lk(mtx_);
    auto res = contributions_.emplace(path, jsonFragment);
    if (!res.second)
    {
        res.first->second = jsonFragment;
    }
    return true;
}

bool HttpOpenApiAccessorImpl::unregisterPathContribution(const std::string& path)
{
    std::lock_guard<std::mutex> lk(mtx_);
    return contributions_.erase(path) > 0;
}

std::string HttpOpenApiAccessorImpl::getComposedOpenApiDocument() const
{
    // For now, return the emitted document verbatim. Contributions are
    // stored and may be merged in a follow-up change.
    std::lock_guard<std::mutex> lk(mtx_);

    // Estimate capacity: base document size + contributions.
    size_t baseLen = strlen(HttpOpenApiDocumentJson);
    size_t contribLen = 0;
    for (const auto& kv : contributions_)
    {
        contribLen += kv.second.size();
    }

    size_t cap = baseLen + contribLen * 2 + 2048;
    DynamicJsonDocument doc(cap);

    // Parse base document.
    DeserializationError err = deserializeJson(doc, HttpOpenApiDocumentJson);
    if (err)
    {
        // Fall back to returning the raw emitted document on parse error.
        return std::string(HttpOpenApiDocumentJson);
    }

    // Ensure paths and components objects exist.
    if (!doc.containsKey("paths"))
    {
        doc.createNestedObject("paths");
    }
    if (!doc.containsKey("components"))
    {
        doc.createNestedObject("components");
    }

    // Merge contributions: stored path fragments are either paths or prefixed components.
    for (const auto& kv : contributions_)
    {
        const std::string& key = kv.first;
        const std::string& value = kv.second;

        if (key.rfind("component:", 0) == 0)
        {
            // component:<name>
            std::string name = key.substr(strlen("component:"));
            DynamicJsonDocument tmp(value.size() + 256);
            if (deserializeJson(tmp, value) == DeserializationError::Ok)
            {
                // Merge under components[name]
                JsonVariant target = doc["components"][name];
                target.set(tmp.as<JsonVariant>());
            }
        }
        else
        {
            // treat as path contribution
            DynamicJsonDocument tmp(value.size() + 256);
            if (deserializeJson(tmp, value) == DeserializationError::Ok)
            {
                // Overwrite or set doc["paths"][key] = tmp
                JsonVariant target = doc["paths"][key];
                target.set(tmp.as<JsonVariant>());
            }
        }
    }

    std::string out;
    serializeJson(doc, out);
    return out;
}

bool HttpOpenApiAccessorImpl::registerRoute(const std::string& route, const JsonDocument& doc)
{
    // Serialize the JsonDocument into a string and store under the route key.
    std::string out;
    serializeJson(doc, out);
    return registerPathContribution(route, out);
}

bool HttpOpenApiAccessorImpl::registerComponent(const std::string& name, const JsonDocument& doc)
{
    std::string out;
    serializeJson(doc, out);
    // Prefix component names to avoid path key collisions.
    return registerPathContribution(std::string("component:") + name, out);
}

} // namespace PicoLED
