#include "render/OutputFactory.h"

#include <utility>

#include "observability/Logger.h"

namespace PicoLED
{

OutputFactory::OutputFactory(Logger* logger) : logger_(logger)
{
}

bool OutputFactory::registerBuilder(std::string type, BuilderFunction builder)
{
    if (type.empty() || !builder)
    {
        return false;
    }

    const auto [_, inserted] = builders_.emplace(std::move(type), std::move(builder));
    if (!inserted && logger_ != nullptr)
    {
        logger_->warn("Output builder already registered for type", std::string("render:output-factory"));
    }

    return inserted;
}

void OutputFactory::clearBuilders()
{
    builders_.clear();
}

std::unique_ptr<lw::IPixelBus<Color>> OutputFactory::buildBus(const OutputDescriptor& descriptor) const
{
    if (descriptor.type.empty())
    {
        if (logger_ != nullptr)
        {
            logger_->warn("Output descriptor type is empty", std::string("render:output-factory"));
        }

        return nullptr;
    }

    const auto iterator = builders_.find(descriptor.type);
    if (iterator == builders_.end())
    {
        if (logger_ != nullptr)
        {
            logger_->warn(std::string("No output builder registered for type: ") + descriptor.type,
                          std::string("render:output-factory"));
        }

        return nullptr;
    }

    return iterator->second(descriptor);
}

} // namespace PicoLED
