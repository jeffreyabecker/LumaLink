#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/http/firmware/HttpFoundationJsonSpecs.h"

namespace lumalink::http_preset_json
{

struct PresetMutationRequest
{
    std::string key;
    JsonVariantConst value;
};

using PresetKeysSpec = lumalink::json::spec::array_of<lumalink::json::spec::string<>>;

using PresetValueSpec = lumalink::json::spec::string<>;

using PresetMutationRequestSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"key", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", lumalink::http_foundation_json::ScalarValueSpec>>;

using PresetKeySpec = lumalink::json::spec::string<>;

} // namespace lumalink::http_preset_json