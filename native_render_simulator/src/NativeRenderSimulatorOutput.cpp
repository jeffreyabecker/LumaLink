#include <algorithm>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>

namespace PicoLED::NativeRenderSimulator::Detail
{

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

} // namespace PicoLED::NativeRenderSimulator::Detail