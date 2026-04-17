#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <LumaLinkJson.h>
#include "IdSpec.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"

namespace lumalink
{

using SceneAbstractParameterTypeSpec = lumalink::json::spec::enum_string<
    SceneAbstractParameterType,
    lumalink::json::spec::enum_values<lumalink::json::spec::enum_value<SceneAbstractParameterType::Slider, "Slider",
                                                                       lumalink::json::schema_meta::title<"Slider">>,
                                      lumalink::json::spec::enum_value<SceneAbstractParameterType::Toggle, "Toggle",
                                                                       lumalink::json::schema_meta::title<"Toggle">>,
                                      lumalink::json::spec::enum_value<SceneAbstractParameterType::Select, "Select",
                                                                       lumalink::json::schema_meta::title<"Select">>,
                                      lumalink::json::spec::enum_value<SceneAbstractParameterType::Lookup, "Lookup",
                                                                       lumalink::json::schema_meta::title<"Lookup">>>>;
using SceneLookupChoiceValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::string<>>;
using SceneLookupChoiceSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", SceneLookupChoiceValueSpec>>;
using SceneBuiltInLookupDefinitionSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"builtInType", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"choices", lumalink::json::spec::array_of<SceneLookupChoiceSpec>>>;
using SceneAbstractParameterDescriptorSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"id", IdSpec>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"type", SceneAbstractParameterTypeSpec>,
    lumalink::json::spec::field<"minValue", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"maxValue", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"defaultValue", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"choices", lumalink::json::spec::array_of<SceneLookupChoiceSpec>>,
    lumalink::json::spec::field<"defaultChoice", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"builtInType", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"unit", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"icon", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;
using SceneScalarValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::number<>,
                                 lumalink::json::spec::boolean<>, lumalink::json::spec::string<>>;
using SceneExpressionValueSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"expr", lumalink::json::spec::string<>>>;
using SceneReferenceValueSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"ref", lumalink::json::spec::string<>>>;
using SceneStageParameterValueSpec =
    lumalink::json::spec::one_of<SceneScalarValueSpec, SceneExpressionValueSpec, SceneReferenceValueSpec>;
using SceneStageParameterBindingSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"parameterId", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", SceneStageParameterValueSpec>>;
using SceneStageParametersSpec = lumalink::json::spec::array_of<SceneStageParameterBindingSpec>;
using SceneStageRecordSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"stageIndex", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"effectId", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"parameters", SceneStageParametersSpec>>;
using SceneDefinitionDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"kind", lumalink::json::spec::string<>>, lumalink::json::spec::field<"id", IdSpec>,
    lumalink::json::spec::field<"displayName", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"description", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"tags", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"abstractParameters",
                                lumalink::json::spec::array_of<SceneAbstractParameterDescriptorSpec>>,
    lumalink::json::spec::field<"stages", lumalink::json::spec::array_of<SceneStageRecordSpec>>>;
using SceneLibrarySpec = lumalink::json::spec::array_of<SceneDefinitionDocumentSpec>;
using SceneBuiltInLookupListSpec = lumalink::json::spec::array_of<SceneBuiltInLookupDefinitionSpec>;
using HomepageSceneCurationSpec = lumalink::json::spec::array_of<IdSpec>;

} // namespace lumalink
