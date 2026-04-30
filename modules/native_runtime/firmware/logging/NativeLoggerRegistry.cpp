#include "NativeLoggerRegistry.h"

#include "NativeLoggers.h"

namespace lumalink::native_runtime::logging
{

NativeLoggerRegistry::NativeLoggerRegistry()
{
}

void NativeLoggerRegistry::installDefaultEmittersAndFormatters()
{
    LoggerRegistry::installDefaultEmittersAndFormatters();

    registerEmitterType(std::make_unique<ConsoleEmitter>());
    registerEmitterType(std::make_unique<FileEmitter>());
    registerFormatterType(std::make_unique<AnsiFormatter>());

    auto defaultEmitter = std::make_unique<EmitterDefinition>();
    defaultEmitter->name = "default";
    defaultEmitter->type = std::string(ConsoleEmitterTypeToken);
    defaultEmitter->delimiter = "\n";
    addOrReplaceEmitter(std::move(defaultEmitter));

    addOrReplaceFormatter(std::make_unique<FormatterDefinition>(
        FormatterDefinition{.name = "default", .type = std::string(AnsiFormatterTypeToken)}));
}

} // namespace lumalink::native_runtime::logging