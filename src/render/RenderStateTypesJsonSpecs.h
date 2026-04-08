#pragma once

#include <array>

#include <json.h>

#include "config/ConfigJsonSpecs.h"
#include "kernel/EffectRegistrationJsonSpecs.h"
#include "render/RenderStateTypes.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::SegmentRenderMode>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::SegmentRenderMode>, 3> values{{
        {"off", lumalink::SegmentRenderMode::Off},
        {"effect", lumalink::SegmentRenderMode::Effect},
        {"external", lumalink::SegmentRenderMode::External},
    }};
};

namespace lumalink
{

using SegmentRenderModeSpec = lumalink::json::spec::enum_string<SegmentRenderMode>;
using NamedValueSpec = config_json::NamedValueSpec<render::EffectParameterValueSpec>;

} // namespace lumalink
