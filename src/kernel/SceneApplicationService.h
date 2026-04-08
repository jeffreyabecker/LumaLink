#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "kernel/SceneExpressionEvaluator.h"
#include "kernel/EffectManager.h"
#include "kernel/RenderingManager.h"
#include "kernel/SceneManager.h"
#include "platform/IRuntimeControlSurface.h"

namespace lumalink
{

using SceneAbstractParameterInputValue = std::variant<int32_t, bool, std::string>;

struct SceneAbstractParameterInput
{
    std::string id;
    SceneAbstractParameterInputValue value = int32_t{0};

    [[nodiscard]] bool operator==(const SceneAbstractParameterInput& other) const = default;
};

struct SceneApplyRequest
{
    std::string sceneId;
    std::vector<std::string> segmentKeys;
    std::vector<SceneAbstractParameterInput> abstractParameters;
    [[nodiscard]] bool operator==(const SceneApplyRequest& other) const = default;
};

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
    SceneApplicationService(const SceneManager& sceneManager, const EffectManager& effectManager,
                            RenderingManager& renderingManager, IRuntimeControlSurface* runtimeControl);

    [[nodiscard]] SceneApplyMutationResult applyScene(const SceneApplyRequest& request) const;

  private:
    const SceneManager& sceneManager_;
    const EffectManager& effectManager_;
    RenderingManager& renderingManager_;
    IRuntimeControlSurface* runtimeControl_ = nullptr;
    SceneExpressionEvaluator expressionEvaluator_{};
};

} // namespace lumalink