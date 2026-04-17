#pragma once

#include <LumaLinkJson.h>

#include <string>
#include <variant>
#include <vector>

#include "modules/effects_core/firmware/scenes/SceneExpressionParser.h"
#include "ICreateRenderingResources.h"
#include "RenderingManager.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "IRuntime.h"

namespace lumalink
{

using SceneAbstractParameterInputValue = std::variant<int32_t, bool, std::string>;

using SceneAbstractParameterInputValueSpec =
    lumalink::json::spec::one_of<lumalink::json::spec::integer<>, lumalink::json::spec::boolean<>,
                                 lumalink::json::spec::string<>>;

struct SceneAbstractParameterInput
{
    std::string id;
    SceneAbstractParameterInputValue value = int32_t{0};

    bool operator==(const SceneAbstractParameterInput& other) const = default;
};

struct SceneApplyRequest
{
    std::string sceneId;
    std::vector<std::string> segmentKeys;
    std::vector<SceneAbstractParameterInput> abstractParameters;
    bool operator==(const SceneApplyRequest& other) const = default;
};

using SceneAbstractParameterInputSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<
                                     "id",
                                     lumalink::json::spec::string<
                                         lumalink::json::opts::not_empty<"scene abstract parameter id is required">>>,
                                 lumalink::json::spec::field<"value", SceneAbstractParameterInputValueSpec>>;

using SceneApplyRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneId", IdSpec>,
    lumalink::json::spec::field<
        "segmentKeys",
        lumalink::json::spec::array_of<
            lumalink::json::spec::string<lumalink::json::opts::not_empty<"segmentKeys must not contain empty keys">>,
            lumalink::json::opts::min_max_elements<1,
                                                   2147483647,
                                                   "segmentKeys must contain at least one target segment">>>,
    lumalink::json::spec::field<"abstractParameters", lumalink::json::spec::array_of<SceneAbstractParameterInputSpec>>>;

enum class SceneApplyMutationOutcome
{
    Applied,
    NoChange,
    InvalidRequest,
    NotFound,
    Conflict,
};

struct SceneApplyMutationResult
{
    SceneApplyMutationOutcome outcome = SceneApplyMutationOutcome::Conflict;
};

class SceneApplicationService
{
  public:
    SceneApplicationService(const SceneManager& sceneManager, const ICreateRenderingResources& renderingResources,
                                                        RenderingManager& renderingManager, IRuntime* runtime);

    void bindEffectManager(const ICreateRenderingResources& renderingResources);

    SceneApplyMutationResult applyScene(const SceneApplyRequest& request) const;

  private:
    const SceneManager& sceneManager_;
    const ICreateRenderingResources* renderingResources_ = nullptr;
    RenderingManager& renderingManager_;
        IRuntime* runtime_ = nullptr;
};

} // namespace lumalink