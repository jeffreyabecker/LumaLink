#include "render/OutputFactory.h"

#include <optional>
#include <sstream>
#include <string_view>
#include <utility>

#include "observability/Logger.h"

namespace lumalink
{

namespace
{

} // namespace

OutputFactory::OutputFactory(Logger* logger) : logger_(logger)
{
}

bool OutputFactory::registerOutputType(OutputTypeDescriptor& descriptor)
{
    if (descriptor.type().empty())
    {
        return false;
    }

    const auto [_, inserted] = builders_.emplace(std::string(descriptor.type()), descriptor);
    if (!inserted && logger_ != nullptr)
    {
        logger_->warn("Output descriptor already registered for type", std::string("render:output-factory"));
    }

    return inserted;
}

void OutputFactory::clearDescriptors()
{
    builders_.clear();
}

const OutputTypeDescriptor* OutputFactory::findDescriptor(JsonObjectConst config) const
{
    const OutputTypeDescriptor* match = nullptr;

    for (const auto& [_, descriptorRef] : builders_)
    {
        const OutputTypeDescriptor& descriptor = descriptorRef.get();
        if (!descriptor.matches(config))
        {
            continue;
        }

        if (match != nullptr)
        {
            return nullptr;
        }

        match = &descriptor;
    }

    return match;
}

std::optional<MessageDispatchError> OutputFactory::validateConfig(JsonObjectConst config) const
{
    const OutputTypeDescriptor* descriptor = findDescriptor(config);
    if (descriptor == nullptr)
    {
        return MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                            "No output descriptor matches the configured properties");
    }

    return descriptor->validate(config);
}

std::unique_ptr<lw::IPixelBus<lw::Color>> OutputFactory::buildBus(JsonObjectConst config) const
{
    const std::string_view key = outputKey(config);
    const OutputTypeDescriptor* descriptor = findDescriptor(config);
    if (descriptor == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("No output descriptor matches the configured properties",
                          std::string("render:output-factory"));
        }

        return nullptr;
    }

    const std::optional<MessageDispatchError> validationError = descriptor->validate(config);
    if (validationError.has_value())
    {
        if (logger_ != nullptr)
        {
            logger_->warn(std::string("Output validation failed for '") + std::string(key) +
                              "': " + validationError->message,
                          std::string("render:output-factory"));
        }

        return nullptr;
    }

    return descriptor->build(config);
}

std::vector<const OutputTypeDescriptor*> OutputFactory::descriptors() const
{
    std::vector<const OutputTypeDescriptor*> descriptors;
    descriptors.reserve(builders_.size());

    for (const auto& [_, descriptorRef] : builders_)
    {
        descriptors.push_back(&descriptorRef.get());
    }

    return descriptors;
}

} // namespace lumalink
