#pragma once

#include <json.h>

#include "config/RenderingConfigs.h"
#include "kernel/EffectRegistrationJsonSpecs.h"
#include "render/RenderStateTypesJsonSpecs.h"

namespace lumalink
{

using SegmentRunConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"out", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"ps", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"pl", lumalink::json::spec::integer<>>>;

using SegmentDefinitionConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"ttl", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"cur", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

using RenderEffectParameterConfigSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"val", render::EffectParameterValueSpec>>;

using RenderEffectStageConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"eid", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"prm", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>>;

using SegmentRenderStateConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"seg", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"en", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"rm", SegmentRenderModeSpec>,
    lumalink::json::spec::field<"pal", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"pp", lumalink::json::spec::array_of<RenderEffectParameterConfigSpec>>,
    lumalink::json::spec::field<"stg", lumalink::json::spec::array_of<RenderEffectStageConfigSpec>>>;

using RenderStateConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segs", lumalink::json::spec::array_of<SegmentRenderStateConfigSpec>>>;

} // namespace lumalink