#pragma once

#include <string_view>

#include "config/RenderingConfigs.h"
#include "render/RenderingJsonSupport.h"

namespace lumalink
{

[[nodiscard]] inline JsonDocument cloneJsonObject(const JsonObjectConst source)
{
    JsonDocument document;
    document.set(source);
    return document;
}

[[nodiscard]] inline JsonDocument cloneOutputDocument(const OutputDefinition& output)
{
    JsonDocument document;
    document.set(output.document.as<JsonVariantConst>());
    return document;
}

[[nodiscard]] inline JsonObjectConst outputJson(const OutputDefinition& output)
{
    return output.document.as<JsonObjectConst>();
}

[[nodiscard]] inline std::string_view outputKey(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Key] | "";
}

[[nodiscard]] inline std::string_view outputTitle(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Title] | "";
}

[[nodiscard]] inline std::string_view outputKey(const OutputDefinition& output)
{
    return outputKey(outputJson(output));
}

[[nodiscard]] inline std::string_view outputTitle(const OutputDefinition& output)
{
    return outputTitle(outputJson(output));
}

} // namespace lumalink