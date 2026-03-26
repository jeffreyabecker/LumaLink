#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ArduinoJson.h>
#include <FS.h>

#include "ColorTypes.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/EffectRegistration.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/ModuleManager.h"
#include "module/ModuleRegistry.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "render/FillEffect.h"
#include "render/PaletteDefinitions.h"
#include "render/RenderSegmentState.h"

namespace PicoLED::NativeRenderSimulator::Detail
{

struct RenderParameterSpec
{
    std::string id{};
    Render::EffectParameterValue value = int32_t{0};
};

struct PaletteSpec
{
    std::string source{};
    std::vector<RenderParameterSpec> parameters{};
};

struct EffectStageSpec
{
    std::string id{};
    std::vector<RenderParameterSpec> parameters{};
    bool enabled = true;
};

struct SimulationConfig
{
    uint32_t pixelCount = 0;
    uint32_t durationTicks = 0;
    std::string outputFormat{};
    PaletteSpec palette{};
    std::vector<EffectStageSpec> effects{};
};

struct NamedSimulationConfig
{
    std::string runName{};
    std::string serializedSpecJson{};
    SimulationConfig config{};
};

struct SimulationRow
{
    uint32_t tickIndex = 0;
    std::vector<uint8_t> pixelBytes{};
};

struct SimulationResult
{
    std::vector<SimulationRow> rows{};
};

struct OutputEncoding
{
    std::string_view name{};
    std::string_view channels{};
    bool sixteenBit = true;
};

class PixelSurface
{
  public:
    explicit PixelSurface(const std::size_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    [[nodiscard]] PixelView& view() { return view_; }

  private:
    [[nodiscard]] PixelView::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<PixelView::ChunkType> makeChunkSpan() { return {chunks_.data(), chunks_.size()}; }

    std::vector<Color> pixels_{};
    std::vector<PixelView::ChunkType> chunks_{};
    PixelView view_{};
};

[[nodiscard]] std::string trimAscii(std::string_view value);
[[nodiscard]] std::string uppercaseAscii(std::string value);
[[nodiscard]] std::string normalizeParameterKey(std::string_view value);
[[nodiscard]] bool isSafeRunNameCharacter(char character);
[[nodiscard]] std::string sanitizeRunName(std::string_view runName);
[[nodiscard]] std::optional<OutputEncoding> tryParseOutputEncoding(std::string_view rawValue);
[[nodiscard]] std::string readFileText(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path inferDefaultOutputPath(const std::filesystem::path& inputPath);
[[nodiscard]] std::filesystem::path appendRunNameToOutputPath(const std::filesystem::path& baseOutputPath,
                                                              std::string_view runName);
[[nodiscard]] bool ensureParentDirectory(const std::filesystem::path& outputPath, std::string& errorMessage);
[[nodiscard]] const JsonObjectConst resolveObject(const JsonObjectConst& parent, const char* key);
[[nodiscard]] const JsonArrayConst resolveArray(const JsonObjectConst& parent, const char* key);
[[nodiscard]] bool parseSimulationDocument(const JsonDocument& document, std::vector<NamedSimulationConfig>& runs,
                                           bool& multiRunInput, std::string& errorMessage);
[[nodiscard]] bool loadParameterSpecsForRuns(const JsonDocument& document,
                                             const PaletteCatalogStore& paletteCatalogStore,
                                             const EffectManager& effectManager,
                                             std::vector<NamedSimulationConfig>& runs, bool multiRunInput,
                                             std::string& errorMessage);
[[nodiscard]] bool simulate(const SimulationConfig& config, const OutputEncoding& outputEncoding,
                            const PaletteCatalogStore& paletteCatalogStore, const EffectManager& effectManager,
                            SimulationResult& result, std::string& errorMessage);
[[nodiscard]] bool writeSimulationOutput(const std::filesystem::path& outputPath, const SimulationConfig& config,
                                         std::string_view specTitle, std::string_view serializedSpecJson,
                                         const SimulationResult& result, std::string& errorMessage);
[[nodiscard]] std::vector<uint8_t> encodePixels(const PixelView& pixels, const OutputEncoding& encoding);
[[nodiscard]] std::span<const Render::EffectParameterDescriptor>
paletteParameterDescriptors(const PaletteCatalogStore& paletteCatalogStore, std::string_view paletteSource);
[[nodiscard]] const Render::EffectRegistration*
resolveEffectRegistration(const EffectManager& effectManager, std::string_view effectId, std::string& errorMessage);
[[nodiscard]] Render::BaseEffectPtr buildEffectRuntime(const EffectManager& effectManager, const EffectStageSpec& spec,
                                                       std::string& errorMessage);

} // namespace PicoLED::NativeRenderSimulator::Detail