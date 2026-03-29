#include "NativeRenderSimulator.h"

#include "PicoLedBuild.h"

#if !PICOLED_PLATFORM_NATIVE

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

#include <filesystem>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include <compat/platform/NativeFileAdapter.h>

#include "NativeRenderSimulatorDetail.h"

#include "NativeRenderSimulatorParsing.cpp"
#include "NativeRenderSimulatorOutput.cpp"
#include "NativeRenderSimulatorRuntime.cpp"

namespace PicoLED::NativeRenderSimulator
{

namespace
{

[[nodiscard]] bool runSimulation(const std::filesystem::path& configPath,
                                 const std::optional<std::filesystem::path>& requestedOutputPath, std::string& message)
{
    const std::string jsonText = Detail::readFileText(configPath);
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

    std::vector<Detail::NamedSimulationConfig> runs;
    bool multiRunInput = false;
    if (!Detail::parseSimulationDocument(document, runs, multiRunInput, message))
    {
        return false;
    }

    const std::filesystem::path baseOutputPath =
        requestedOutputPath.has_value() ? *requestedOutputPath : Detail::inferDefaultOutputPath(configPath);

    std::error_code errorCode;
    const std::filesystem::path tempRoot = std::filesystem::temp_directory_path(errorCode) / "picoled-native-simulator";
    if (errorCode)
    {
        message = "Failed to determine native simulator temp directory";
        return false;
    }

    std::filesystem::create_directories(tempRoot, errorCode);
    if (errorCode)
    {
        message = "Failed to initialize native simulator data root";
        return false;
    }

    HttpServerAdvanced::Compat::platform::NativeFS fileSystem(tempRoot.generic_string());
    const std::string configRoot = "/config";
    ConfigurationManager configurationManager(fileSystem, configRoot.c_str());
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

    if (!Detail::loadParameterSpecsForRuns(document, paletteCatalogStore, effectManager, runs, multiRunInput, message))
    {
        return false;
    }

    for (const Detail::NamedSimulationConfig& run : runs)
    {
        const std::optional<Detail::OutputEncoding> outputEncoding =
            Detail::tryParseOutputEncoding(run.config.outputFormat);
        if (!outputEncoding.has_value())
        {
            message = run.runName.empty()
                          ? "Unsupported output format: " + run.config.outputFormat
                          : "Run '" + run.runName + "': unsupported output format: " + run.config.outputFormat;
            return false;
        }

        Detail::SimulationResult result;
        if (!Detail::simulate(run.config, *outputEncoding, paletteCatalogStore, effectManager, result, message))
        {
            if (!run.runName.empty())
            {
                message = "Run '" + run.runName + "': " + message;
            }

            return false;
        }

        const std::filesystem::path outputPath =
            multiRunInput ? Detail::appendRunNameToOutputPath(baseOutputPath, run.runName) : baseOutputPath;
        if (!Detail::writeSimulationOutput(outputPath, run.config, specTitle, run.serializedSpecJson, result, message))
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