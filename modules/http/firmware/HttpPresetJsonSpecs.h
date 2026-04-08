#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <json.h>

#include "modules/http/firmware/HttpFoundationJsonSpecs.h"

namespace lumalink::http_preset_json
{

struct PresetKeysResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<std::string> keys;

    [[nodiscard]] bool operator==(const PresetKeysResponse& other) const = default;
};

struct PresetValueResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string key;
    bool found = false;
    std::optional<std::string> value = std::nullopt;

    [[nodiscard]] bool operator==(const PresetValueResponse& other) const = default;
};

struct PresetMutationRequest
{
    std::string key;
    JsonVariantConst value;
};

struct PresetMutationResponse
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string key;

    [[nodiscard]] bool operator==(const PresetMutationResponse& other) const = default;
};

using PresetKeysResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"keys", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;

using PresetValueResponseSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"found", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"value", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;

using PresetMutationRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", lumalink::http_foundation_json::ScalarValueSpec>>;

using PresetMutationResponseSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"schemaVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"stateVersion", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"key", lumalink::json::spec::string<>>>;

} // namespace lumalink::http_preset_json