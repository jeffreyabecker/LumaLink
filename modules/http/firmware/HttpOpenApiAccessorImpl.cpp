#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"

#include <cstring>
#include <string>

#include <ArduinoJson.h>

namespace lumalink
{

namespace
{

constexpr const char* BaseOpenApiDocumentJson = R"json({
    "openapi": "3.1.0",
    "info": {
        "title": "LumaLink HTTP API",
        "version": "0.1.0"
    },
    "paths": {
        "/api/openapi.json": {
            "get": {
                "operationId": "getOpenApiDocument",
                "summary": "Get the emitted OpenAPI document."
            }
        },
        "/api/system/runtime": {
            "get": {
                "operationId": "getSystemRuntimeStatus",
                "summary": "Get runtime status."
            }
        }
    },
    "components": {}
})json";

} // namespace

std::string_view HttpOpenApiAccessorImpl::getOpenApiDocument() const noexcept
{
    return std::string_view{BaseOpenApiDocumentJson};
}

bool HttpOpenApiAccessorImpl::registerPathContribution(const std::string& path, const std::string& jsonFragment)
{
    auto res = contributions_.emplace(path, jsonFragment);
    if (!res.second)
    {
        res.first->second = jsonFragment;
    }
    return true;
}

bool HttpOpenApiAccessorImpl::unregisterPathContribution(const std::string& path)
{
    return contributions_.erase(path) > 0;
}

std::string HttpOpenApiAccessorImpl::getComposedOpenApiDocument() const
{
    const std::string_view baseDocument = getOpenApiDocument();
    size_t baseLen = baseDocument.size();
    size_t contribLen = 0;
    for (const auto& kv : contributions_)
    {
        contribLen += kv.second.size();
    }

    size_t cap = (baseLen + contribLen) * 8 + 4096;
    DynamicJsonDocument doc(cap);

    DeserializationError err = deserializeJson(doc, baseDocument);
    if (err)
    {
        return std::string(baseDocument);
    }

    JsonObject paths = doc["paths"].is<JsonObject>() ? doc["paths"].as<JsonObject>() : doc["paths"].to<JsonObject>();
    JsonObject components =
        doc["components"].is<JsonObject>() ? doc["components"].as<JsonObject>() : doc["components"].to<JsonObject>();

    for (const auto& kv : contributions_)
    {
        const std::string& key = kv.first;
        const std::string& value = kv.second;

        if (key.rfind("component:", 0) == 0)
        {
            std::string name = key.substr(strlen("component:"));
            DynamicJsonDocument tmp(value.size() + 256);
            if (deserializeJson(tmp, value) == DeserializationError::Ok)
            {
                JsonObject target = components[name.c_str()].is<JsonObject>()
                                        ? components[name.c_str()].as<JsonObject>()
                                        : components[name.c_str()].to<JsonObject>();
                JsonObjectConst source = tmp.as<JsonObjectConst>();
                for (JsonPairConst item : source)
                {
                    target[item.key()] = item.value();
                }
            }
        }
        else
        {
            DynamicJsonDocument tmp(value.size() + 256);
            if (deserializeJson(tmp, value) == DeserializationError::Ok)
            {
                JsonObject target = paths[key.c_str()].is<JsonObject>() ? paths[key.c_str()].as<JsonObject>()
                                                                        : paths[key.c_str()].to<JsonObject>();
                JsonObjectConst source = tmp.as<JsonObjectConst>();
                for (JsonPairConst item : source)
                {
                    target[item.key()] = item.value();
                }
            }
        }
    }

    std::string out;
    serializeJson(doc, out);
    return out;
}

bool HttpOpenApiAccessorImpl::registerRoute(const std::string& route, const JsonDocument& doc)
{
    auto existing = contributions_.find(route);
    if (existing != contributions_.end())
    {
        DynamicJsonDocument merged(existing->second.size() + measureJson(doc) + 512);
        if (deserializeJson(merged, existing->second) != DeserializationError::Ok)
        {
            contributions_.erase(existing);
        }
        else
        {
            JsonObject targetRoot = merged.as<JsonObject>();
            JsonObjectConst sourceRoot = doc.as<JsonObjectConst>();
            for (JsonPairConst item : sourceRoot)
            {
                if (item.value().is<JsonObjectConst>())
                {
                    JsonObject targetMethod = targetRoot[item.key()].is<JsonObject>()
                                                  ? targetRoot[item.key()].as<JsonObject>()
                                                  : targetRoot[item.key()].to<JsonObject>();
                    JsonObjectConst sourceMethod = item.value().as<JsonObjectConst>();
                    for (JsonPairConst methodField : sourceMethod)
                    {
                        targetMethod[methodField.key()] = methodField.value();
                    }
                }
                else
                {
                    targetRoot[item.key()] = item.value();
                }
            }

            std::string out;
            serializeJson(merged, out);
            existing->second = std::move(out);
            return true;
        }
    }

    std::string out;
    serializeJson(doc, out);
    return registerPathContribution(route, out);
}

bool HttpOpenApiAccessorImpl::registerComponent(const std::string& name, const JsonDocument& doc)
{
    const std::string contributionKey = std::string("component:") + name;
    auto existing = contributions_.find(contributionKey);
    if (existing != contributions_.end())
    {
        DynamicJsonDocument merged(existing->second.size() + measureJson(doc) + 512);
        if (deserializeJson(merged, existing->second) != DeserializationError::Ok)
        {
            contributions_.erase(existing);
        }
        else
        {
            JsonObject targetRoot = merged.as<JsonObject>();
            JsonObjectConst sourceRoot = doc.as<JsonObjectConst>();
            for (JsonPairConst item : sourceRoot)
            {
                targetRoot[item.key()] = item.value();
            }

            std::string out;
            serializeJson(merged, out);
            existing->second = std::move(out);
            return true;
        }
    }

    std::string out;
    serializeJson(doc, out);
    return registerPathContribution(contributionKey, out);
}

} // namespace lumalink
