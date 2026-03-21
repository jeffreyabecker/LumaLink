#include "NativeRenderSimulator.h"

#if !defined(NATIVE_BUILD)

#include <ostream>

namespace PicoLED::NativeRenderSimulator
{

int runCli(int argc, char** argv, std::ostream& output, std::ostream& error)
{
    (void)argc;
    (void)argv;
    (void)output;
    (void)error;
    return -1;
}

} // namespace PicoLED::NativeRenderSimulator

#else

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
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

namespace PicoLED::NativeRenderSimulator
{

namespace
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

[[nodiscard]] std::string trimAscii(const std::string_view value)
{
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])) != 0)
    {
        ++start;
    }

    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0)
    {
        --end;
    }

    return std::string(value.substr(start, end - start));
}

[[nodiscard]] std::string uppercaseAscii(std::string value)
{
    for (char& character : value)
    {
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    }

    return value;
}

[[nodiscard]] std::string normalizeParameterKey(const std::string_view value)
{
    std::string normalized = trimAscii(value);
    for (char& character : normalized)
    {
        if (character == '-' || character == '.' || character == ' ')
        {
            character = '_';
            continue;
        }

        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }

    return normalized;
}

[[nodiscard]] bool isSafeRunNameCharacter(const char character)
{
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '-' || character == '_';
}

[[nodiscard]] std::string sanitizeRunName(const std::string_view runName)
{
    std::string sanitized;
    sanitized.reserve(runName.size());

    for (const char character : runName)
    {
        sanitized.push_back(isSafeRunNameCharacter(character) ? character : '-');
    }

    while (!sanitized.empty() && sanitized.front() == '-')
    {
        sanitized.erase(sanitized.begin());
    }

    while (!sanitized.empty() && sanitized.back() == '-')
    {
        sanitized.pop_back();
    }

    return sanitized.empty() ? std::string("run") : sanitized;
}

[[nodiscard]] std::optional<OutputEncoding> tryParseOutputEncoding(const std::string_view rawValue)
{
    static constexpr std::array<OutputEncoding, 6> SupportedEncodings = {
        OutputEncoding{"RGB8", "RGB", false},     OutputEncoding{"RGB16", "RGB", true},
        OutputEncoding{"RGBW8", "RGBW", false},   OutputEncoding{"RGBW16", "RGBW", true},
        OutputEncoding{"RGBCW8", "RGBCW", false}, OutputEncoding{"RGBCW16", "RGBCW", true},
    };

    const std::string normalized = uppercaseAscii(trimAscii(rawValue));
    for (const OutputEncoding& encoding : SupportedEncodings)
    {
        if (encoding.name == normalized)
        {
            return encoding;
        }
    }

    return std::nullopt;
}

[[nodiscard]] std::string readFileText(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        return {};
    }

    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

[[nodiscard]] std::filesystem::path inferDefaultOutputPath(const std::filesystem::path& inputPath)
{
    std::filesystem::path outputPath = inputPath;
    if (outputPath.has_extension() && outputPath.extension() == ".json")
    {
        outputPath.replace_extension(".txt");
        return outputPath;
    }

    outputPath += ".txt";
    return outputPath;
}

[[nodiscard]] std::filesystem::path appendRunNameToOutputPath(const std::filesystem::path& baseOutputPath,
                                                              const std::string_view runName)
{
    const std::string sanitizedRunName = sanitizeRunName(runName);
    std::filesystem::path outputPath = baseOutputPath;
    const std::filesystem::path parentPath = outputPath.parent_path();
    const std::string stem = outputPath.stem().string();
    const std::string extension = outputPath.has_extension() ? outputPath.extension().string() : std::string(".txt");
    const std::string fileName = stem + "-" + sanitizedRunName + extension;
    return parentPath.empty() ? std::filesystem::path(fileName) : parentPath / fileName;
}

[[nodiscard]] bool ensureParentDirectory(const std::filesystem::path& outputPath, std::string& errorMessage)
{
    const std::filesystem::path parentPath = outputPath.parent_path();
    if (parentPath.empty())
    {
        return true;
    }

    std::error_code errorCode;
    std::filesystem::create_directories(parentPath, errorCode);
    if (errorCode)
    {
        errorMessage = "Failed to create output directory: " + parentPath.string();
        return false;
    }

    return true;
}

[[nodiscard]] const JsonObjectConst resolveObject(const JsonObjectConst& parent, const char* key)
{
    if (!parent[key].is<JsonObjectConst>())
    {
        return JsonObjectConst();
    }

    return parent[key].as<JsonObjectConst>();
}

[[nodiscard]] const JsonArrayConst resolveArray(const JsonObjectConst& parent, const char* key)
{
    if (!parent[key].is<JsonArrayConst>())
    {
        return JsonArrayConst();
    }

    return parent[key].as<JsonArrayConst>();
}

[[nodiscard]] const Render::EffectParameterDescriptor*
findParameterDescriptor(const std::span<const Render::EffectParameterDescriptor> descriptors, const std::string_view id)
{
    const std::string normalizedId = normalizeParameterKey(id);
    const auto iterator = std::find_if(descriptors.begin(), descriptors.end(),
                                       [&normalizedId](const Render::EffectParameterDescriptor& descriptor)
                                       { return descriptor.id == normalizedId; });
    return iterator == descriptors.end() ? nullptr : &(*iterator);
}

[[nodiscard]] bool shouldSkipInlineParameterKey(const std::string_view key,
                                                const std::span<const std::string_view> reservedKeys)
{
    const std::string normalizedKey = normalizeParameterKey(key);
    return std::find(reservedKeys.begin(), reservedKeys.end(), normalizedKey) != reservedKeys.end();
}

[[nodiscard]] bool appendParameterSpec(const std::string_view parameterId, const JsonVariantConst& parameterValue,
                                       const std::span<const Render::EffectParameterDescriptor> descriptors,
                                       std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    const Render::EffectParameterDescriptor* descriptor = findParameterDescriptor(descriptors, parameterId);
    if (descriptor == nullptr)
    {
        errorMessage = "Unknown parameter id: " + std::string(parameterId);
        return false;
    }

    RenderParameterSpec parameter;
    parameter.id = descriptor->id;
    parameter.value = Render::Detail::readEffectParameterValue(parameterValue, descriptor->valueType);
    parameters.push_back(std::move(parameter));
    return true;
}

[[nodiscard]] bool parseParameterArray(const JsonArrayConst& parameterArray,
                                       const std::span<const Render::EffectParameterDescriptor> descriptors,
                                       std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    for (const JsonVariantConst parameterValue : parameterArray)
    {
        if (!parameterValue.is<JsonObjectConst>())
        {
            errorMessage = "Each parameter entry must be an object with id and value fields";
            return false;
        }

        const JsonObjectConst parameterObject = parameterValue.as<JsonObjectConst>();
        const std::string id = normalizeParameterKey(parameterObject["id"] | "");
        if (id.empty())
        {
            errorMessage = "Parameter id must not be empty";
            return false;
        }

        if (!appendParameterSpec(id, parameterObject["value"], descriptors, parameters, errorMessage))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool parseParameterObject(const JsonObjectConst& parameterObject,
                                        const std::span<const Render::EffectParameterDescriptor> descriptors,
                                        const std::span<const std::string_view> reservedKeys,
                                        std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    for (const JsonPairConst keyValue : parameterObject)
    {
        const std::string_view rawKey = keyValue.key().c_str();
        if (shouldSkipInlineParameterKey(rawKey, reservedKeys))
        {
            continue;
        }

        if (!appendParameterSpec(rawKey, keyValue.value(), descriptors, parameters, errorMessage))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool parseEffectHeader(const JsonObjectConst& effectObject, EffectStageSpec& effect,
                                     std::optional<JsonObjectConst>& compactParameterObject, std::string& errorMessage)
{
    if (effectObject["id"].is<const char*>() || effectObject["effectId"].is<const char*>())
    {
        effect.id = trimAscii(effectObject["id"].is<const char*>() ? (effectObject["id"] | "")
                                                                   : (effectObject["effectId"] | ""));
        effect.enabled = effectObject["enabled"] | true;
        compactParameterObject.reset();
        return true;
    }

    std::optional<JsonObjectConst> nestedParameters;
    std::string nestedEffectId;
    std::size_t memberCount = 0;
    for (const JsonPairConst keyValue : effectObject)
    {
        ++memberCount;
        nestedEffectId = trimAscii(keyValue.key().c_str());
        if (nestedEffectId.empty())
        {
            errorMessage = "Effect id must not be empty";
            return false;
        }

        if (!keyValue.value().is<JsonObjectConst>())
        {
            errorMessage = "Compact effect entries must map the effect id to a parameter object";
            return false;
        }

        nestedParameters = keyValue.value().as<JsonObjectConst>();
    }

    if (memberCount != 1)
    {
        errorMessage = "Each compact effect entry must contain exactly one effect id key";
        return false;
    }

    effect.id = std::move(nestedEffectId);
    effect.enabled = true;
    compactParameterObject = nestedParameters;
    return true;
}

[[nodiscard]] bool parseSingleSimulationConfig(const JsonObjectConst& root, SimulationConfig& config,
                                               std::string& errorMessage)
{
    config.pixelCount = root["pixelCount"].is<uint32_t>() ? (root["pixelCount"] | uint32_t{0})
                                                          : (root["pixelViewLength"] | uint32_t{0});
    config.durationTicks = root["durationTicks"].is<uint32_t>() ? (root["durationTicks"] | uint32_t{0})
                           : root["durationMs"].is<uint32_t>()  ? (root["durationMs"] | uint32_t{0})
                                                                : (root["duration"] | uint32_t{0});

    const std::string format =
        trimAscii(root["outputFormat"].is<const char*>() ? (root["outputFormat"] | "") : (root["channelFormat"] | ""));
    config.outputFormat = format;

    const JsonVariantConst paletteValue = root["palette"];
    const JsonObjectConst paletteObject =
        paletteValue.is<JsonObjectConst>() ? paletteValue.as<JsonObjectConst>() : JsonObjectConst();
    if (paletteValue.is<const char*>())
    {
        config.palette.source = trimAscii(paletteValue | "");
    }
    else if (!paletteObject.isNull())
    {
        if (paletteObject["id"].is<const char*>())
        {
            config.palette.source = trimAscii(paletteObject["id"] | "");
        }
        else if (paletteObject["source"].is<const char*>())
        {
            config.palette.source = trimAscii(paletteObject["source"] | "");
        }
        else
        {
            config.palette.source = trimAscii(root["paletteSource"] | "");
        }
    }
    else
    {
        config.palette.source = trimAscii(root["paletteSource"] | "");
    }

    if (config.pixelCount == 0)
    {
        errorMessage = "pixelCount must be greater than zero";
        return false;
    }

    if (config.durationTicks == 0)
    {
        errorMessage = "durationTicks must be greater than zero";
        return false;
    }

    if (!tryParseOutputEncoding(config.outputFormat).has_value())
    {
        errorMessage = "outputFormat must be one of RGB8, RGB16, RGBW8, RGBW16, RGBCW8, or RGBCW16";
        return false;
    }

    const JsonArrayConst directEffects = resolveArray(root, "effects");
    const JsonArrayConst effectsArray = !directEffects.isNull() ? directEffects : resolveArray(root, "effectStages");
    for (const JsonVariantConst effectValue : effectsArray)
    {
        if (!effectValue.is<JsonObjectConst>())
        {
            errorMessage = "Each effect entry must be an object";
            return false;
        }

        const JsonObjectConst effectObject = effectValue.as<JsonObjectConst>();
        EffectStageSpec effect;
        std::optional<JsonObjectConst> compactParameterObject;
        if (!parseEffectHeader(effectObject, effect, compactParameterObject, errorMessage))
        {
            return false;
        }

        if (effect.id.empty())
        {
            errorMessage = "Effect id must not be empty";
            return false;
        }

        config.effects.push_back(std::move(effect));
    }

    return true;
}

[[nodiscard]] bool parseSimulationDocument(const JsonDocument& document, std::vector<NamedSimulationConfig>& runs,
                                           bool& multiRunInput, std::string& errorMessage)
{
    if (!document.is<JsonObjectConst>())
    {
        errorMessage = "Simulation JSON root must be an object";
        return false;
    }

    const JsonObjectConst root = document.as<JsonObjectConst>();
    const JsonObjectConst runsObject = resolveObject(root, "runs");
    if (runsObject.isNull())
    {
        NamedSimulationConfig run;
        run.runName.clear();
        serializeJson(root, run.serializedSpecJson);
        if (!parseSingleSimulationConfig(root, run.config, errorMessage))
        {
            return false;
        }

        runs.push_back(std::move(run));
        multiRunInput = false;
        return true;
    }

    multiRunInput = true;
    for (const JsonPairConst runEntry : runsObject)
    {
        const std::string runName = trimAscii(runEntry.key().c_str());
        if (runName.empty())
        {
            errorMessage = "Run names must not be empty";
            return false;
        }

        if (!runEntry.value().is<JsonObjectConst>())
        {
            errorMessage = "Each named run must be a simulation object";
            return false;
        }

        NamedSimulationConfig run;
        run.runName = runName;
        const JsonObjectConst runObject = runEntry.value().as<JsonObjectConst>();
        serializeJson(runObject, run.serializedSpecJson);
        if (!parseSingleSimulationConfig(runObject, run.config, errorMessage))
        {
            errorMessage = "Run '" + runName + "': " + errorMessage;
            return false;
        }

        runs.push_back(std::move(run));
    }

    if (runs.empty())
    {
        errorMessage = "Multi-run input must contain at least one named run";
        return false;
    }

    return true;
}

[[nodiscard]] RuntimePaletteHandle resolvePalette(const PaletteCatalogStore& paletteCatalogStore,
                                                  const std::string_view paletteSource, std::string& errorMessage)
{
    if (!paletteSource.empty() && !paletteSourceLooksLikeStops(paletteSource) &&
        paletteCatalogStore.findPalette(paletteSource) == nullptr)
    {
        errorMessage = "Unknown palette source: " + std::string(paletteSource);
        return nullptr;
    }

    RuntimePaletteHandle palette = paletteCatalogStore.createPalette(paletteSource);
    if (palette == nullptr)
    {
        errorMessage = "Failed to create palette runtime";
    }

    return palette;
}

[[nodiscard]] std::span<const Render::EffectParameterDescriptor>
paletteParameterDescriptors(const PaletteCatalogStore& paletteCatalogStore, const std::string_view paletteSource)
{
    if (paletteSource.empty() || paletteSourceLooksLikeStops(paletteSource))
    {
        return {};
    }

    const PaletteCatalogEntry* entry = paletteCatalogStore.findPalette(paletteSource);
    if (entry == nullptr)
    {
        return {};
    }

    return std::span<const Render::EffectParameterDescriptor>(entry->parameters.data(), entry->parameters.size());
}

[[nodiscard]] std::string serializeParameterValue(const Render::EffectParameterValue& value)
{
    if (std::holds_alternative<int32_t>(value))
    {
        return std::to_string(std::get<int32_t>(value));
    }

    if (std::holds_alternative<float>(value))
    {
        return std::to_string(std::get<float>(value));
    }

    if (std::holds_alternative<bool>(value))
    {
        return std::get<bool>(value) ? "true" : "false";
    }

    return std::get<std::string>(value);
}

void applyPaletteParameters(RuntimePaletteInterface& palette, const std::vector<RenderParameterSpec>& parameters)
{
    if (parameters.empty())
    {
        return;
    }

    std::vector<std::string> texts;
    texts.reserve(parameters.size());
    for (const RenderParameterSpec& parameter : parameters)
    {
        texts.push_back(serializeParameterValue(parameter.value));
    }

    std::vector<RuntimePaletteInterface::SettingsEntry> settings;
    settings.reserve(parameters.size());
    for (std::size_t index = 0; index < parameters.size(); ++index)
    {
        settings.emplace_back(parameters[index].id.c_str(), texts[index].c_str());
    }

    palette.updateSettings(settings);
}

[[nodiscard]] const Render::EffectRegistration* resolveEffectRegistration(const EffectManager& effectManager,
                                                                          const std::string_view effectId,
                                                                          std::string& errorMessage)
{
    const std::string_view resolvedId = effectId.empty() ? EffectsCoreModule::DefaultEffectId : effectId;
    const Render::EffectRegistration* registration = effectManager.find(resolvedId);
    if (registration == nullptr)
    {
        errorMessage = "Unknown effect id: " + std::string(resolvedId);
        return nullptr;
    }

    return registration;
}

[[nodiscard]] Render::BaseEffectPtr buildEffectRuntime(const EffectManager& effectManager, const EffectStageSpec& spec,
                                                       std::string& errorMessage)
{
    if (!spec.enabled)
    {
        return nullptr;
    }

    const Render::EffectRegistration* registration = resolveEffectRegistration(effectManager, spec.id, errorMessage);
    if (registration == nullptr)
    {
        return nullptr;
    }

    Render::BaseEffectPtr effect = registration->createInstance();
    if (effect == nullptr)
    {
        errorMessage = "Failed to create effect runtime for id: " + std::string(registration->id);
        return nullptr;
    }

    if (!spec.parameters.empty())
    {
        std::vector<std::pair<std::string_view, Render::EffectParameterValue>> parameters;
        parameters.reserve(spec.parameters.size());
        for (const RenderParameterSpec& parameter : spec.parameters)
        {
            parameters.emplace_back(parameter.id, parameter.value);
        }

        Render::EffectRenderingContext context{};
        effect->setParameters(parameters, context);
    }

    return effect;
}

[[nodiscard]] uint16_t channelValue(const Color& color, const char channel)
{
    return color[channel];
}

[[nodiscard]] uint8_t downscaleToU8(const uint16_t value)
{
    return static_cast<uint8_t>((static_cast<uint32_t>(value) + 128U) / 257U);
}

void appendLittleEndianU16(std::vector<uint8_t>& output, const uint16_t value)
{
    output.push_back(static_cast<uint8_t>(value & 0x00FFU));
    output.push_back(static_cast<uint8_t>((value >> 8) & 0x00FFU));
}

void appendLittleEndianU32(std::ostream& output, const uint32_t value)
{
    const std::array<uint8_t, 4> bytes = {
        static_cast<uint8_t>(value & 0x000000FFU),
        static_cast<uint8_t>((value >> 8) & 0x000000FFU),
        static_cast<uint8_t>((value >> 16) & 0x000000FFU),
        static_cast<uint8_t>((value >> 24) & 0x000000FFU),
    };
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void appendLittleEndianU16(std::ostream& output, const uint16_t value)
{
    const std::array<uint8_t, 2> bytes = {
        static_cast<uint8_t>(value & 0x00FFU),
        static_cast<uint8_t>((value >> 8) & 0x00FFU),
    };
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

[[nodiscard]] uint8_t bytesPerChannel(const OutputEncoding& encoding)
{
    return encoding.sixteenBit ? 2U : 1U;
}

[[nodiscard]] uint8_t channelCount(const OutputEncoding& encoding)
{
    return static_cast<uint8_t>(encoding.channels.size());
}

[[nodiscard]] uint32_t pixelPayloadSize(const OutputEncoding& encoding)
{
    return static_cast<uint32_t>(channelCount(encoding)) * bytesPerChannel(encoding);
}

[[nodiscard]] std::vector<uint8_t> encodePixels(const PixelView& pixels, const OutputEncoding& encoding)
{
    std::vector<uint8_t> encoded;
    encoded.reserve(pixels.size() * pixelPayloadSize(encoding));

    for (const Color& pixel : pixels)
    {
        for (const char channel : encoding.channels)
        {
            const uint16_t value = channelValue(pixel, channel);
            if (encoding.sixteenBit)
            {
                appendLittleEndianU16(encoded, value);
            }
            else
            {
                encoded.push_back(downscaleToU8(value));
            }
        }
    }

    return encoded;
}

[[nodiscard]] bool writeSimulationOutput(const std::filesystem::path& outputPath, const SimulationConfig& config,
                                         const std::string_view specTitle, const std::string_view serializedSpecJson,
                                         const SimulationResult& result, std::string& errorMessage)
{
    if (!ensureParentDirectory(outputPath, errorMessage))
    {
        return false;
    }

    std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
    if (!output)
    {
        errorMessage = "Failed to open output file: " + outputPath.string();
        return false;
    }

    const std::optional<OutputEncoding> encoding = tryParseOutputEncoding(config.outputFormat);
    if (!encoding.has_value())
    {
        errorMessage = "Unsupported output format: " + config.outputFormat;
        return false;
    }

    static constexpr uint16_t FormatVersion = 3;
    static constexpr uint16_t HeaderSize = 40;
    static constexpr std::array<char, 4> Magic = {'P', 'L', 'S', 'R'};

    if (result.rows.size() > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()))
    {
        errorMessage = "Rendered frame count exceeds file format limits";
        return false;
    }

    if (serializedSpecJson.size() > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()))
    {
        errorMessage = "Serialized spec exceeds file format limits";
        return false;
    }

    if (specTitle.size() > static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()))
    {
        errorMessage = "Spec title exceeds file format limits";
        return false;
    }

    const uint32_t expectedPixelBytes = config.pixelCount * pixelPayloadSize(*encoding);
    const uint32_t titleByteLength = static_cast<uint32_t>(specTitle.size());
    const uint32_t specByteLength = static_cast<uint32_t>(serializedSpecJson.size());

    output.write(Magic.data(), static_cast<std::streamsize>(Magic.size()));
    appendLittleEndianU16(output, FormatVersion);
    appendLittleEndianU16(output, HeaderSize);
    appendLittleEndianU32(output, config.durationTicks);
    appendLittleEndianU32(output, config.pixelCount);
    appendLittleEndianU32(output, static_cast<uint32_t>(result.rows.size()));

    std::array<char, 8> formatField{};
    const std::string_view formatName = encoding->name;
    std::copy_n(formatName.begin(), std::min(formatName.size(), formatField.size()), formatField.begin());
    output.write(formatField.data(), static_cast<std::streamsize>(formatField.size()));

    output.put(static_cast<char>(channelCount(*encoding)));
    output.put(static_cast<char>(bytesPerChannel(*encoding)));
    appendLittleEndianU16(output, 0);
    appendLittleEndianU32(output, titleByteLength);
    appendLittleEndianU32(output, specByteLength);

    for (const SimulationRow& row : result.rows)
    {
        if (row.pixelBytes.size() != expectedPixelBytes)
        {
            errorMessage = "Rendered frame payload size does not match output format";
            return false;
        }

        appendLittleEndianU32(output, row.tickIndex);
        output.write(reinterpret_cast<const char*>(row.pixelBytes.data()),
                     static_cast<std::streamsize>(row.pixelBytes.size()));
    }

    if (titleByteLength > 0U)
    {
        output.write(specTitle.data(), static_cast<std::streamsize>(specTitle.size()));
    }

    if (specByteLength > 0U)
    {
        output.write(serializedSpecJson.data(), static_cast<std::streamsize>(serializedSpecJson.size()));
    }

    if (!output)
    {
        errorMessage = "Failed while writing output file: " + outputPath.string();
        return false;
    }

    return true;
}

[[nodiscard]] bool loadParameterSpecs(const JsonObjectConst& root, const PaletteCatalogStore& paletteCatalogStore,
                                      const EffectManager& effectManager, SimulationConfig& config,
                                      std::string& errorMessage)
{
    static constexpr std::array<std::string_view, 3> PaletteReservedKeys = {"id", "source", "parameters"};
    static constexpr std::array<std::string_view, 4> EffectReservedKeys = {"id", "effectid", "enabled", "parameters"};

    const JsonVariantConst paletteValue = root["palette"];
    const JsonObjectConst paletteObject =
        paletteValue.is<JsonObjectConst>() ? paletteValue.as<JsonObjectConst>() : JsonObjectConst();
    const JsonArrayConst paletteParameters =
        !paletteObject.isNull() ? resolveArray(paletteObject, "parameters") : resolveArray(root, "paletteParameters");
    const std::span<const Render::EffectParameterDescriptor> paletteDescriptors =
        paletteParameterDescriptors(paletteCatalogStore, config.palette.source);
    if (!paletteParameters.isNull() &&
        !parseParameterArray(paletteParameters, paletteDescriptors, config.palette.parameters, errorMessage))
    {
        return false;
    }
    if (paletteParameters.isNull() && !paletteObject.isNull() &&
        !parseParameterObject(paletteObject, paletteDescriptors, PaletteReservedKeys, config.palette.parameters,
                              errorMessage))
    {
        return false;
    }

    const JsonArrayConst directEffects = resolveArray(root, "effects");
    const JsonArrayConst effectsArray = !directEffects.isNull() ? directEffects : resolveArray(root, "effectStages");
    std::size_t index = 0;
    for (const JsonVariantConst effectValue : effectsArray)
    {
        if (!effectValue.is<JsonObjectConst>())
        {
            errorMessage = "Each effect entry must be an object";
            return false;
        }

        const JsonObjectConst effectObject = effectValue.as<JsonObjectConst>();
        EffectStageSpec& effect = config.effects[index];
        std::optional<JsonObjectConst> compactParameterObject;
        if (!parseEffectHeader(effectObject, effect, compactParameterObject, errorMessage))
        {
            return false;
        }

        if (!effect.enabled)
        {
            ++index;
            continue;
        }

        const Render::EffectRegistration* registration =
            resolveEffectRegistration(effectManager, effect.id, errorMessage);
        if (registration == nullptr)
        {
            return false;
        }

        const JsonArrayConst legacyParameters = resolveArray(effectObject, "parameters");
        if (!legacyParameters.isNull() &&
            !parseParameterArray(legacyParameters, registration->parameters, effect.parameters, errorMessage))
        {
            return false;
        }

        if (legacyParameters.isNull() && compactParameterObject.has_value() &&
            !parseParameterObject(*compactParameterObject, registration->parameters, {}, effect.parameters,
                                  errorMessage))
        {
            return false;
        }

        if (legacyParameters.isNull() && !compactParameterObject.has_value() &&
            !parseParameterObject(effectObject, registration->parameters, EffectReservedKeys, effect.parameters,
                                  errorMessage))
        {
            return false;
        }

        ++index;
    }

    return true;
}

[[nodiscard]] bool loadParameterSpecsForRuns(const JsonDocument& document,
                                             const PaletteCatalogStore& paletteCatalogStore,
                                             const EffectManager& effectManager,
                                             std::vector<NamedSimulationConfig>& runs, bool multiRunInput,
                                             std::string& errorMessage)
{
    const JsonObjectConst root = document.as<JsonObjectConst>();
    if (!multiRunInput)
    {
        return loadParameterSpecs(root, paletteCatalogStore, effectManager, runs.front().config, errorMessage);
    }

    const JsonObjectConst runsObject = resolveObject(root, "runs");
    for (NamedSimulationConfig& run : runs)
    {
        const JsonObjectConst runObject = resolveObject(runsObject, run.runName.c_str());
        if (runObject.isNull())
        {
            errorMessage = "Missing run object for '" + run.runName + "'";
            return false;
        }

        if (!loadParameterSpecs(runObject, paletteCatalogStore, effectManager, run.config, errorMessage))
        {
            errorMessage = "Run '" + run.runName + "': " + errorMessage;
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool simulate(const SimulationConfig& config, const OutputEncoding& outputEncoding,
                            const PaletteCatalogStore& paletteCatalogStore, const EffectManager& effectManager,
                            SimulationResult& result, std::string& errorMessage)
{
    PixelSurface surface(config.pixelCount);

    RenderSegmentState segment;
    segment.segmentKey = "native-simulator";
    segment.renderMode = SegmentRenderMode::Effect;
    segment.pixels = surface.view();

    segment.palette = resolvePalette(paletteCatalogStore, config.palette.source, errorMessage);
    if (segment.palette == nullptr)
    {
        return false;
    }
    applyPaletteParameters(*segment.palette, config.palette.parameters);

    if (config.effects.empty())
    {
        const EffectStageSpec defaultStage;
        Render::BaseEffectPtr effect = buildEffectRuntime(effectManager, defaultStage, errorMessage);
        if (effect == nullptr)
        {
            return false;
        }

        segment.effectStages.push_back(std::move(effect));
    }
    else
    {
        segment.effectStages.reserve(config.effects.size());
        for (const EffectStageSpec& effectSpec : config.effects)
        {
            Render::BaseEffectPtr effect = buildEffectRuntime(effectManager, effectSpec, errorMessage);
            if (effectSpec.enabled && effect == nullptr)
            {
                return false;
            }

            segment.effectStages.push_back(std::move(effect));
        }
    }

    uint32_t tick = 0;
    while (tick < config.durationTicks)
    {
        const RenderSegmentState::FrameRenderResult frameResult = segment.renderDueFrame(tick);
        if (frameResult.rendered)
        {
            result.rows.push_back(SimulationRow{
                .tickIndex = tick,
                .pixelBytes = encodePixels(segment.pixels, outputEncoding),
            });
        }

        if (segment.nextEligibleFrameIndex != 0U && segment.nextEligibleFrameIndex > tick)
        {
            tick = segment.nextEligibleFrameIndex;
            continue;
        }

        ++tick;
    }

    return true;
}

[[nodiscard]] bool runSimulation(const std::filesystem::path& configPath,
                                 const std::optional<std::filesystem::path>& requestedOutputPath, std::string& message)
{
    const std::string jsonText = readFileText(configPath);
    if (jsonText.empty())
    {
        message = "Failed to read simulation config: " + configPath.string();
        return false;
    }

    JsonDocument document;
    const DeserializationError parseError = deserializeJson(document, jsonText);
    if (parseError)
    {
        message = std::string("Failed to parse simulation JSON: ") + parseError.c_str();
        return false;
    }

    const std::string specTitle = configPath.filename().string();

    std::vector<NamedSimulationConfig> runs;
    bool multiRunInput = false;
    if (!parseSimulationDocument(document, runs, multiRunInput, message))
    {
        return false;
    }

    const std::filesystem::path baseOutputPath =
        requestedOutputPath.has_value() ? *requestedOutputPath : inferDefaultOutputPath(configPath);

    std::error_code errorCode;
    const std::filesystem::path tempRoot = std::filesystem::temp_directory_path(errorCode) / "picoled-native-simulator";
    if (errorCode)
    {
        message = "Failed to determine native simulator temp directory";
        return false;
    }

    FS filesystem(tempRoot);
    ConfigurationManager configurationManager(filesystem, "/config");
    if (!configurationManager.begin())
    {
        message = "Failed to initialize native simulator configuration manager";
        return false;
    }

    EffectManager effectManager;

    PaletteCatalogStore paletteCatalogStore;
    if (!paletteCatalogStore.begin())
    {
        message = "Failed to initialize palette catalog";
        return false;
    }

    ModuleManager moduleManager;
    if (!initializeModules(moduleManager))
    {
        message = "Failed to initialize built-in modules";
        return false;
    }

    ServiceRegistry services;
    services.set(ServiceRegistry::EffectManagerServiceTag, &effectManager);
    services.set(ServiceRegistry::PaletteCatalogStoreServiceTag, &paletteCatalogStore);
    if (!moduleManager.configure(services))
    {
        message = "Failed to apply built-in module contributions";
        return false;
    }

    if (!loadParameterSpecsForRuns(document, paletteCatalogStore, effectManager, runs, multiRunInput, message))
    {
        return false;
    }

    for (const NamedSimulationConfig& run : runs)
    {
        const std::optional<OutputEncoding> outputEncoding = tryParseOutputEncoding(run.config.outputFormat);
        if (!outputEncoding.has_value())
        {
            message = run.runName.empty()
                          ? "Unsupported output format: " + run.config.outputFormat
                          : "Run '" + run.runName + "': unsupported output format: " + run.config.outputFormat;
            return false;
        }

        SimulationResult result;
        if (!simulate(run.config, *outputEncoding, paletteCatalogStore, effectManager, result, message))
        {
            if (!run.runName.empty())
            {
                message = "Run '" + run.runName + "': " + message;
            }

            return false;
        }

        const std::filesystem::path outputPath =
            multiRunInput ? appendRunNameToOutputPath(baseOutputPath, run.runName) : baseOutputPath;
        if (!writeSimulationOutput(outputPath, run.config, specTitle, run.serializedSpecJson, result, message))
        {
            if (!run.runName.empty())
            {
                message = "Run '" + run.runName + "': " + message;
            }

            return false;
        }
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(tempRoot, cleanupError);
    return true;
}

void writeUsage(std::ostream& output)
{
    output << "Usage:\n";
    output << "  program.exe simulate <config.json> [output.txt]\n";
    output << "  program.exe --help\n";
}

} // namespace

int runCli(int argc, char** argv, std::ostream& output, std::ostream& error)
{
    if (argc <= 1)
    {
        return -1;
    }

    const std::string_view command = argv[1] != nullptr ? std::string_view(argv[1]) : std::string_view{};
    if (command == "--help" || command == "-h")
    {
        writeUsage(output);
        return 0;
    }

    if (command != "simulate")
    {
        return -1;
    }

    if (argc < 3 || argv[2] == nullptr)
    {
        writeUsage(error);
        return 2;
    }

    const std::optional<std::filesystem::path> outputPath =
        (argc >= 4 && argv[3] != nullptr) ? std::optional<std::filesystem::path>(std::filesystem::path(argv[3]))
                                          : std::nullopt;

    std::string message;
    if (!runSimulation(argv[2], outputPath, message))
    {
        error << message << '\n';
        return 1;
    }

    if (outputPath.has_value())
    {
        output << "Simulation written to " << outputPath->string() << '\n';
    }
    else
    {
        output << "Simulation output written next to " << argv[2] << '\n';
    }

    return 0;
}

} // namespace PicoLED::NativeRenderSimulator

#endif