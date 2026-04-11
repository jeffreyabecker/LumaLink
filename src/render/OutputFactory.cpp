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
    OutputDefinitionCodec::bindOutputTypes(this);
}

OutputFactory::~OutputFactory()
{
    if (OutputDefinitionCodec::describedOutputTypes() == this)
    {
        OutputDefinitionCodec::bindOutputTypes(nullptr);
    }
}

bool OutputFactory::registerOutputType(OutputTypeDescriptor& descriptor)
{
    OutputDefinitionCodec::bindOutputTypes(this);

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

const OutputTypeDescriptor* OutputFactory::findDescriptor(std::string_view discriminator) const
{
    if (discriminator.empty())
    {
        return nullptr;
    }

    const auto iterator = builders_.find(std::string(discriminator));
    return iterator == builders_.end() ? nullptr : &iterator->second.get();
}

std::unique_ptr<lw::IPixelBus<lw::Color>> OutputFactory::buildBus(const OutputDefinition& config) const
{
    const OutputTypeDescriptor* descriptor = findDescriptor(config.info.type);
    if (descriptor == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("No output descriptor matches the configured properties",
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
