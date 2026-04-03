#pragma once

#include <optional>

#include "kernel/PresetValueStore.h"

namespace PicoLED
{

enum class HttpPresetMutationOutcome
{
    Ok,
    InvalidRequest,
    NotFound,
    Conflict,
};

struct HttpPresetMutationResult
{
    HttpPresetMutationOutcome outcome = HttpPresetMutationOutcome::Conflict;
    uint32_t stateVersion = 0;
    std::string key{};
};

class HttpPresetService
{
  public:
    explicit HttpPresetService(PresetValueStore& presetValueStore);

    [[nodiscard]] std::vector<std::string> keys(std::string_view startsWith) const;
    [[nodiscard]] std::optional<std::string> getValue(std::string_view key) const;
    [[nodiscard]] std::optional<std::string> validateKey(std::string_view key) const;
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] HttpPresetMutationResult setValue(std::string_view key, std::string_view value) const;
    [[nodiscard]] HttpPresetMutationResult removeValue(std::string_view key) const;

  private:
    PresetValueStore& presetValueStore_;
};

} // namespace PicoLED