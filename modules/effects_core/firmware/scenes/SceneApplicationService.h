#pragma once

#include <LumaLinkJson.h>

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "modules/effects_core/firmware/scenes/SceneExpressionEvaluator.h"
#include "kernel/IFindEffectRegistrations.h"
#include "kernel/RenderingManager.h"
#include "modules/effects_core/firmware/scenes/SceneManager.h"
#include "platform/IRuntimeControlSurface.h"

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
    lumalink::json::spec::object<lumalink::json::spec::field<"id", lumalink::json::spec::string<>>,
                                 lumalink::json::spec::field<"value", SceneAbstractParameterInputValueSpec>>;

using SceneApplyRequestSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"sceneId", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"segmentKeys", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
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
    uint32_t stateVersion = 0;
    std::optional<uint32_t> previousStateVersion = std::nullopt;
};

class SceneApplicationService
{
  public:
        SceneApplicationService(const SceneManager& sceneManager, const IFindEffectRegistrations& effectManager,
                            RenderingManager& renderingManager, IRuntimeControlSurface* runtimeControl);

        void bindEffectManager(const IFindEffectRegistrations& effectManager);

     SceneApplyMutationResult applyScene(const SceneApplyRequest& request) const;

  private:
    const SceneManager& sceneManager_;
        const IFindEffectRegistrations* effectManager_ = nullptr;
    RenderingManager& renderingManager_;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
    SceneExpressionEvaluator expressionEvaluator_{};
};

} // namespace lumalink