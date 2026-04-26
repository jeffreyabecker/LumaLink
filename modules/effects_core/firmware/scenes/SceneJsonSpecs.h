#pragma once

#include <array>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <LumaLinkJson.h>
#include "IdSpec.h"
#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"
#include "modules/effects_core/firmware/scenes/SceneTypes.h"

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

class SceneStageParameterMapCodec
{
  public:
    template <typename InnerSpec, typename T>
    static lumalink::json::expected<T> decode(const JsonVariantConst source, const lumalink::json::decode_state& state)
    {
        static_assert(std::is_same_v<T, SceneStageParameterMap>,
                      "SceneStageParameterMapCodec only supports SceneStageParameterMap");

        SceneStageParameterMap parameters;
        if (source.isNull())
        {
            return parameters;
        }

        if (!source.is<JsonObjectConst>())
        {
            return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                lumalink::json::error_code::unexpected_type, state.context, "expected stage parameters object"));
        }

        for (const JsonPairConst member : source.as<JsonObjectConst>())
        {
            const std::string parameterId(member.key().c_str());
            if (parameterId.empty())
            {
                return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                    lumalink::json::error_code::validation_failed, state.context,
                    "scene stage parameter ids must not be empty"));
            }

            auto decoded =
                lumalink::json::deserialize<SceneStageParameterValue, SceneStageParameterValueSpec>(member.value());
            if (!decoded.has_value())
            {
                return std::unexpected(decoded.error());
            }

            parameters.emplace(parameterId, std::move(*decoded));
        }

        return parameters;
    }

    template <typename InnerSpec, typename T>
    static lumalink::json::expected_void encode(const T& value, JsonVariant destination,
                                                const lumalink::json::encode_state& state)
    {
        static_assert(std::is_same_v<T, SceneStageParameterMap>,
                      "SceneStageParameterMapCodec only supports SceneStageParameterMap");

        JsonObject object = destination.is<JsonObject>() ? destination.as<JsonObject>() : destination.to<JsonObject>();
        for (const auto& [parameterId, parameterValue] : value)
        {
            if (parameterId.empty())
            {
                return std::unexpected(lumalink::json::detail::make_error<InnerSpec>(
                    lumalink::json::error_code::validation_failed, state.context,
                    "scene stage parameter ids must not be empty"));
            }

            auto encoded = lumalink::json::serialize<SceneStageParameterValueSpec>(parameterValue, object[parameterId]);
            if (!encoded.has_value())
            {
                return encoded;
            }
        }

        return {};
    }

    template <typename InnerSpec> static lumalink::json::expected_void emit_schema(JsonVariant destination)
    {
        JsonObject schema = destination.to<JsonObject>();
        schema["type"] = "object";

        JsonDocument valueSchemaDocument;
        auto result = lumalink::json::generate_schema<SceneStageParameterValueSpec>(valueSchemaDocument);
        if (!result.has_value())
        {
            return result;
        }

        schema["additionalProperties"].set(valueSchemaDocument.as<JsonVariantConst>());
        return {};
    }
};

using SceneStageParametersSpec =
    lumalink::json::spec::with_codec<lumalink::json::spec::any<>, SceneStageParameterMapCodec>;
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
