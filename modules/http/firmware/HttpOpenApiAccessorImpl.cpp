#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include "modules/http/firmware/generated/HttpOpenApiDocument.h"
#include <ArduinoJson.h>

namespace PicoLED
{

std::string_view HttpOpenApiAccessorImpl::getOpenApiDocument() const noexcept
{
    return HttpOpenApiDocumentJson;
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
    return std::string(HttpOpenApiDocumentJson);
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
