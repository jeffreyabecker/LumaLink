#include "NativeLoggerRegistry.h"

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

    addOrReplaceEmitter(std::make_unique<EmitterDefinition>(EmitterDefinition{
        .name = "default",
        .type = ConsoleEmitterTypeToken,
        .delimiter = "\n",
    }));

    addOrReplaceFormatter(
        std::make_unique<FormatterDefinition>(FormatterDefinition{.name = "default", .type = AnsiFormatterTypeToken}));
}

} // namespace lumalink::native_runtime::logging