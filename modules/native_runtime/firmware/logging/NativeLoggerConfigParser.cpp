#include "NativeLoggerConfigParser.h"

#include "NativeLoggers.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace lumalink::native_runtime::logging
{

namespace
{

constexpr std::string_view EmittersPropertyName = "emitters";
constexpr std::string_view FormattersPropertyName = "formatters";
constexpr std::string_view LoggersPropertyName = "loggers";
constexpr std::string_view TypePropertyName = "type";
constexpr std::string_view LevelPropertyName = "level";
constexpr std::string_view EmitterPropertyName = "emitter";
constexpr std::string_view FormatterPropertyName = "formatter";
constexpr std::string_view DelimiterPropertyName = "delimiter";
constexpr std::string_view StreamPropertyName = "stream";
constexpr std::string_view PathPropertyName = "path";

std::string variantKindDescription(const JsonVariantConst& variant)
{
    if (variant.is<JsonObjectConst>())
    {
        return "object";
    }

    if (variant.is<std::string_view>() || variant.is<const char*>())
    {
        return "string";
    }

    if (variant.isNull())
    {
        return "null";
    }

    return "value";
}

std::string readDelimiter(const JsonObjectConst& object)
{
    if (object[DelimiterPropertyName].is<std::string_view>())
    {
        return std::string(object[DelimiterPropertyName].as<std::string_view>());
    }

    if (object[DelimiterPropertyName].is<const char*>())
    {
        return std::string(object[DelimiterPropertyName].as<const char*>());
    }

    return "\n";
}

std::string makeInlineEmitterName(const std::string& loggerName)
{
    return loggerName + ".inline-emitter";
}

std::string makeInlineFormatterName(const std::string& loggerName)
{
    return loggerName + ".inline-formatter";
}

std::string normalizeFileMutexKey(const std::string& path)
{
    return std::filesystem::path(path).lexically_normal().generic_string();
}

} // namespace

std::expected<void, std::string> NativeLoggerConfigParser::populateRegistryFromPayload(std::string_view payload,
                                                                                       NativeLoggerRegistry& registry)
{
    JsonDocument document;
    const DeserializationError error = deserializeJson(document, payload.data(), payload.size());
    if (error != DeserializationError::Ok)
    {
        return std::unexpected("Failed to parse logger config JSON: " + std::string(error.c_str()));
    }

    if (!document.is<JsonObjectConst>())
    {
        return std::unexpected("Logger config root must be a JSON object");
    }

    return populateRegistryFromJson(document.as<JsonObjectConst>(), registry);
}

std::expected<void, std::string> NativeLoggerConfigParser::populateRegistryFromJson(const JsonObjectConst& root,
                                                                                    NativeLoggerRegistry& registry)
{
    if (root[EmittersPropertyName].is<JsonObjectConst>())
    {
        auto result = parseEmitters(root[EmittersPropertyName].as<JsonObjectConst>(), registry);
        if (!result)
        {
            return result;
        }
    }

    if (root[FormattersPropertyName].is<JsonObjectConst>())
    {
        auto result = parseFormatters(root[FormattersPropertyName].as<JsonObjectConst>(), registry);
        if (!result)
        {
            return result;
        }
    }

    if (root[LoggersPropertyName].is<JsonObjectConst>())
    {
        auto result = parseLoggers(root[LoggersPropertyName].as<JsonObjectConst>(), registry);
        if (!result)
        {
            return result;
        }
    }

    return {};
}

std::expected<void, std::string> NativeLoggerConfigParser::parseEmitters(const JsonObjectConst& emittersObject,
                                                                         NativeLoggerRegistry& registry)
{
    for (const JsonPairConst pair : emittersObject)
    {
        if (!pair.value().is<JsonObjectConst>())
        {
            return std::unexpected("Emitter `" + std::string(pair.key().c_str()) + "` must be an object");
        }

        auto emitterDefinition = parseEmitterDefinition(pair.key().c_str(), pair.value().as<JsonObjectConst>());
        if (!emitterDefinition)
        {
            return std::unexpected(emitterDefinition.error());
        }

        registry.addOrReplaceEmitter(std::move(*emitterDefinition));
    }

    return {};
}

std::expected<void, std::string> NativeLoggerConfigParser::parseFormatters(const JsonObjectConst& formattersObject,
                                                                           NativeLoggerRegistry& registry)
{
    for (const JsonPairConst pair : formattersObject)
    {
        if (!pair.value().is<JsonObjectConst>())
        {
            return std::unexpected("Formatter `" + std::string(pair.key().c_str()) + "` must be an object");
        }

        auto formatterDefinition = parseFormatterDefinition(pair.key().c_str(), pair.value().as<JsonObjectConst>());
        if (!formatterDefinition)
        {
            return std::unexpected(formatterDefinition.error());
        }

        registry.addOrReplaceFormatter(std::move(*formatterDefinition));
    }

    return {};
}

std::expected<void, std::string> NativeLoggerConfigParser::parseLoggers(const JsonObjectConst& loggersObject,
                                                                        NativeLoggerRegistry& registry)
{
    for (const JsonPairConst pair : loggersObject)
    {
        if (!pair.value().is<JsonObjectConst>())
        {
            return std::unexpected("Logger `" + std::string(pair.key().c_str()) + "` must be an object");
        }

        auto loggerDefinition = parseLoggerDefinition(pair.key().c_str(), pair.value().as<JsonObjectConst>(), registry);
        if (!loggerDefinition)
        {
            return std::unexpected(loggerDefinition.error());
        }

        registry.addOrReplaceLogger(std::move(*loggerDefinition));
    }

    return {};
}

std::expected<std::unique_ptr<EmitterDefinition>, std::string>
NativeLoggerConfigParser::parseEmitterDefinition(const std::string& emitterName, const JsonObjectConst& emitterObject)
{
    std::string type;
    if (emitterObject[TypePropertyName].is<std::string_view>())
    {
        type = std::string(emitterObject[TypePropertyName].as<std::string_view>());
    }
    else if (emitterObject[TypePropertyName].is<const char*>())
    {
        type = std::string(emitterObject[TypePropertyName].as<const char*>());
    }
    else
    {
        return std::unexpected("Emitter `" + emitterName + "` must define a string `type`");
    }

    if (type == std::string(NilEmitterTypeToken))
    {
        auto definition = std::make_unique<EmitterDefinition>();
        definition->name = emitterName;
        definition->type = std::string(NilEmitterTypeToken);
        definition->delimiter = readDelimiter(emitterObject);
        return definition;
    }

    if (type == std::string(ConsoleEmitterTypeToken))
    {
        std::string streamName;
        if (emitterObject[StreamPropertyName].is<std::string_view>())
        {
            streamName = std::string(emitterObject[StreamPropertyName].as<std::string_view>());
        }
        else if (emitterObject[StreamPropertyName].is<const char*>())
        {
            streamName = std::string(emitterObject[StreamPropertyName].as<const char*>());
        }
        else
        {
            streamName = "log";
        }

        auto definition = std::make_unique<StreamEmitterDefinition>();
        definition->name = emitterName;
        definition->type = std::string(ConsoleEmitterTypeToken);
        definition->delimiter = readDelimiter(emitterObject);
        definition->stream = consoleStreamForName(streamName);
        definition->streamMutex = consoleMutex();

        if (!definition->stream)
        {
            return std::unexpected("Emitter `" + emitterName + "` uses unsupported console stream `" + streamName +
                                   "`");
        }

        return definition;
    }

    if (type == std::string(FileEmitterTypeToken))
    {
        std::string path;
        if (emitterObject[PathPropertyName].is<std::string_view>())
        {
            path = std::string(emitterObject[PathPropertyName].as<std::string_view>());
        }
        else if (emitterObject[PathPropertyName].is<const char*>())
        {
            path = std::string(emitterObject[PathPropertyName].as<const char*>());
        }
        else
        {
            return std::unexpected("Emitter `" + emitterName + "` with type `file` must define a string `path`");
        }

        const std::filesystem::path filePath(path);
        const std::filesystem::path parentPath = filePath.parent_path();
        if (!parentPath.empty())
        {
            std::error_code createDirectoriesError;
            std::filesystem::create_directories(parentPath, createDirectoriesError);
            if (createDirectoriesError)
            {
                return std::unexpected("Emitter `" + emitterName + "` could not create parent directory `" +
                                       parentPath.generic_string() + "`");
            }
        }

        auto fileStream = std::make_shared<std::ofstream>(filePath, std::ios::app);
        if (!fileStream->is_open())
        {
            return std::unexpected("Emitter `" + emitterName + "` could not open file `" + path + "`");
        }

        auto definition = std::make_unique<StreamEmitterDefinition>();
        definition->name = emitterName;
        definition->type = std::string(FileEmitterTypeToken);
        definition->delimiter = readDelimiter(emitterObject);
        definition->stream = std::move(fileStream);
        definition->streamMutex = fileMutexForPath(path);
        return definition;
    }

    return std::unexpected("Emitter `" + emitterName + "` uses unsupported type `" + type + "`");
}

std::expected<std::unique_ptr<FormatterDefinition>, std::string>
NativeLoggerConfigParser::parseFormatterDefinition(const std::string& formatterName,
                                                   const JsonObjectConst& formatterObject)
{
    std::string type;
    if (formatterObject[TypePropertyName].is<std::string_view>())
    {
        type = std::string(formatterObject[TypePropertyName].as<std::string_view>());
    }
    else if (formatterObject[TypePropertyName].is<const char*>())
    {
        type = std::string(formatterObject[TypePropertyName].as<const char*>());
    }
    else
    {
        return std::unexpected("Formatter `" + formatterName + "` must define a string `type`");
    }

    if (type == std::string(EmptyFormatterTypeToken) || type == std::string(BasicFormatterTypeToken) ||
        type == "colored-console" || type == std::string(AnsiFormatterTypeToken))
    {
        auto definition = std::make_unique<FormatterDefinition>();
        definition->name = formatterName;
        definition->type = (type == "colored-console") ? std::string(AnsiFormatterTypeToken) : type;
        return definition;
    }

    return std::unexpected("Formatter `" + formatterName + "` uses unsupported type `" + type + "`");
}

std::expected<std::unique_ptr<LoggerDefinition>, std::string>
NativeLoggerConfigParser::parseLoggerDefinition(const std::string& loggerName, const JsonObjectConst& loggerObject,
                                                NativeLoggerRegistry& registry)
{
    auto definition = std::make_unique<LoggerDefinition>();
    definition->name = loggerName;

    if (loggerObject[LevelPropertyName].is<std::string_view>())
    {
        definition->level = lumalink::logging::parseLogLevel(loggerObject[LevelPropertyName].as<std::string_view>());
    }
    else if (loggerObject[LevelPropertyName].is<const char*>())
    {
        definition->level = lumalink::logging::parseLogLevel(loggerObject[LevelPropertyName].as<const char*>());
    }

    if (loggerObject[EmitterPropertyName].isNull())
    {
        return std::unexpected("Logger `" + loggerName + "` must define `emitter`");
    }

    if (loggerObject[FormatterPropertyName].isNull())
    {
        return std::unexpected("Logger `" + loggerName + "` must define `formatter`");
    }

    auto emitterReference = resolveEmitterReference(loggerName, loggerObject[EmitterPropertyName], registry);
    if (!emitterReference)
    {
        return std::unexpected(emitterReference.error());
    }
    definition->emitter = *emitterReference;

    auto formatterReference = resolveFormatterReference(loggerName, loggerObject[FormatterPropertyName], registry);
    if (!formatterReference)
    {
        return std::unexpected(formatterReference.error());
    }
    definition->formatter = *formatterReference;

    return definition;
}

std::expected<std::string, std::string>
NativeLoggerConfigParser::resolveEmitterReference(const std::string& loggerName, const JsonVariantConst& emitterValue,
                                                  NativeLoggerRegistry& registry)
{
    if (emitterValue.is<std::string_view>())
    {
        return std::string(emitterValue.as<std::string_view>());
    }

    if (emitterValue.is<const char*>())
    {
        return std::string(emitterValue.as<const char*>());
    }

    if (!emitterValue.is<JsonObjectConst>())
    {
        return std::unexpected("Logger `" + loggerName + "` emitter must be a string reference or object, found " +
                               variantKindDescription(emitterValue));
    }

    const std::string inlineEmitterName = makeInlineEmitterName(loggerName);
    auto emitterDefinition = parseEmitterDefinition(inlineEmitterName, emitterValue.as<JsonObjectConst>());
    if (!emitterDefinition)
    {
        return std::unexpected(emitterDefinition.error());
    }

    registry.addOrReplaceEmitter(std::move(*emitterDefinition));
    return inlineEmitterName;
}

std::expected<std::string, std::string> NativeLoggerConfigParser::resolveFormatterReference(
    const std::string& loggerName, const JsonVariantConst& formatterValue, NativeLoggerRegistry& registry)
{
    if (formatterValue.is<std::string_view>())
    {
        return std::string(formatterValue.as<std::string_view>());
    }

    if (formatterValue.is<const char*>())
    {
        return std::string(formatterValue.as<const char*>());
    }

    if (!formatterValue.is<JsonObjectConst>())
    {
        return std::unexpected("Logger `" + loggerName + "` formatter must be a string reference or object, found " +
                               variantKindDescription(formatterValue));
    }

    const std::string inlineFormatterName = makeInlineFormatterName(loggerName);
    auto formatterDefinition = parseFormatterDefinition(inlineFormatterName, formatterValue.as<JsonObjectConst>());
    if (!formatterDefinition)
    {
        return std::unexpected(formatterDefinition.error());
    }

    registry.addOrReplaceFormatter(std::move(*formatterDefinition));
    return inlineFormatterName;
}

std::shared_ptr<std::mutex> NativeLoggerConfigParser::consoleMutex() const
{
    static std::shared_ptr<std::mutex> sharedConsoleMutex = std::make_shared<std::mutex>();
    return sharedConsoleMutex;
}

std::shared_ptr<std::mutex> NativeLoggerConfigParser::fileMutexForPath(const std::string& path)
{
    static std::mutex mutexMapMutex;
    static std::unordered_map<std::string, std::shared_ptr<std::mutex>> sharedFileMutexes;

    const std::string normalizedPath = normalizeFileMutexKey(path);

    std::lock_guard<std::mutex> lock(mutexMapMutex);

    const auto found = sharedFileMutexes.find(normalizedPath);
    if (found != sharedFileMutexes.end())
    {
        return found->second;
    }

    auto sharedMutex = std::make_shared<std::mutex>();
    sharedFileMutexes.emplace(normalizedPath, sharedMutex);
    return sharedMutex;
}

std::shared_ptr<std::ostream> NativeLoggerConfigParser::consoleStreamForName(std::string_view streamName)
{
    if (streamName == "err")
    {
        return std::shared_ptr<std::ostream>(&std::cerr, [](std::ostream*) {});
    }

    if (streamName == "out")
    {
        return std::shared_ptr<std::ostream>(&std::cout, [](std::ostream*) {});
    }

    if (streamName == "log")
    {
        return std::shared_ptr<std::ostream>(&std::clog, [](std::ostream*) {});
    }

    return {};
}

} // namespace lumalink::native_runtime::logging