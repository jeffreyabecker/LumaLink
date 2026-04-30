#include "NativeLoggers.h"

#include <ostream>

namespace lumalink::native_runtime::logging
{

std::string AnsiFormatter::Colorization::toAnsiCode() const
{
    return "\033[" + std::string(bold ? "1;" : "0;") + std::to_string(foreground) + ";" + std::to_string(background) +
           "m";
}

std::string AnsiFormatter::format(const LogEvent& event, const FormatterDefinition* definition) const
{
    (void)definition;
    const std::string levelName = std::string(logLevelName(event.level));
    const Colorization colorization = getColorization(event.level);
    return colorization.toAnsiCode() + "[" + levelName + "]\033[0m " + event.message;
}

std::string_view AnsiFormatter::type() const
{
    return AnsiFormatterTypeToken;
}

StreamEmitterBase::StreamEmitterBase(std::string_view type) : type_(type)
{
}

void StreamEmitterBase::emit(const std::string& message, const EmitterDefinition* definition) const
{
    if (definition == nullptr || definition->type != type_)
    {
        return;
    }

    const StreamEmitterDefinition* streamDefinition = dynamic_cast<const StreamEmitterDefinition*>(definition);
    if (streamDefinition == nullptr || !streamDefinition->stream || !streamDefinition->streamMutex)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(*streamDefinition->streamMutex);
    (*streamDefinition->stream) << message << streamDefinition->delimiter;
}

std::string_view StreamEmitterBase::type() const
{
    return type_;
}

ConsoleEmitter::ConsoleEmitter() : StreamEmitterBase(ConsoleEmitterTypeToken)
{
}

FileEmitter::FileEmitter() : StreamEmitterBase(FileEmitterTypeToken)
{
}

} // namespace lumalink::native_runtime::logging