#pragma once

#include <array>

#include <json.h>

#include "kernel/SceneApplicationService.h"
#include "kernel/SceneManager.h"

template <> struct lumalink::json::traits::enum_strings<lumalink::SceneAbstractParameterType>
{
    static constexpr std::array<lumalink::json::traits::enum_mapping_entry<lumalink::SceneAbstractParameterType>, 4>
        values{{
            {"Slider", lumalink::SceneAbstractParameterType::Slider},
            {"Toggle", lumalink::SceneAbstractParameterType::Toggle},
            {"Select", lumalink::SceneAbstractParameterType::Select},
            {"Lookup", lumalink::SceneAbstractParameterType::Lookup},
        }};
};

namespace lumalink
{

using SceneAbstractParameterTypeSpec = lumalink::json::spec::enum_string<SceneAbstractParameterType>;
using SceneLookupChoiceValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::string<>>;
using SceneAbstractParameterInputValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::boolean<>,
                                 lumalink::json::spec::string<>>;

} // namespace lumalink
