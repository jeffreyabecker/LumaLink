#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "config/RenderingConfigs.h"
#include "core/IPixelBus.h"

namespace PicoLED
{

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

struct OutputIssue
{
    std::string key;
    std::string code;
    std::string message;
};

struct OutputValidationResult
{
    std::vector<OutputIssue> issues;

    [[nodiscard]] bool ok() const;
    void addIssue(std::string_view key, std::string_view code, std::string_view message);
};

class OutputFactory
{
  public:
    [[nodiscard]] static OutputValidationResult validate(const OutputsConfig& config);
    [[nodiscard]] static std::unique_ptr<lw::IPixelBus<Color>> buildBus(const OutputConfig& config);
};

} // namespace PicoLED