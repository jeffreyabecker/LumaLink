#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <span>
#include <vector>

#include "render/BaseEffect.h"
#include "colors/palette/PaletteDomain.h"
#include "module/OutputTypeSpecs.h"

namespace lumalink
{

class ICreateRenderingResources : public IDescribeOutputTypes
{
  public:
    virtual ~ICreateRenderingResources() = default;

    virtual bool registerOutputType(OutputTypeDescriptor& descriptor) = 0;
    virtual void clearOutputTypes() = 0;
    virtual const OutputTypeDescriptor* findOutputDescriptor(std::string_view type) const = 0;
    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> createOutputBus(const OutputDefinition& config) const = 0;

    virtual render::BaseEffectPtr createEffect(std::string_view effectId) const = 0;
    virtual RuntimePaletteHandle createPalette(std::string_view source) const = 0;
};

class DefaultRenderingResourcesProvider : public ICreateRenderingResources
{
  private:
    std::map<std::string, std::reference_wrapper<OutputTypeDescriptor>> outputBuilders_{};

    lw::colors::palettes::Palette<lw::Color> defaultPalette_
    {
        {0, lw::Color{0, 0, 0}},
        {
            PaletteDomainMaxIndex, lw::Color{255, 255, 255}
        }
    };

  public:
    DefaultRenderingResourcesProvider()
    {
        OutputDefinitionCodec::bindOutputTypes(this);
    }

    ~DefaultRenderingResourcesProvider() override
    {
        if (OutputDefinitionCodec::describedOutputTypes() == this)
        {
            OutputDefinitionCodec::bindOutputTypes(nullptr);
        }
    }

    bool registerOutputType(OutputTypeDescriptor& descriptor) override
    {
        OutputDefinitionCodec::bindOutputTypes(this);

        if (descriptor.type().empty())
        {
            return false;
        }

        const auto [_, inserted] = outputBuilders_.emplace(std::string(descriptor.type()), descriptor);
        return inserted;
    }

    void clearOutputTypes() override
    {
        outputBuilders_.clear();
    }

    const OutputTypeDescriptor* findOutputDescriptor(std::string_view type) const override
    {
        if (type.empty())
        {
            return nullptr;
        }

        const auto iterator = outputBuilders_.find(std::string(type));
        return iterator == outputBuilders_.end() ? nullptr : &iterator->second.get();
    }

    std::vector<const OutputTypeDescriptor*> descriptors() const override
    {
        std::vector<const OutputTypeDescriptor*> descriptors;
        descriptors.reserve(outputBuilders_.size());

        for (const auto& [_, descriptorRef] : outputBuilders_)
        {
            descriptors.push_back(&descriptorRef.get());
        }

        return descriptors;
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> createOutputBus(const OutputDefinition& config) const override
    {
        const OutputTypeDescriptor* descriptor = findOutputDescriptor(config.info.type);
        if (descriptor == nullptr)
        {
            return nullptr;
        }

        return descriptor->build(config);
    }

        render::BaseEffectPtr createEffect(std::string_view effectId) const override
    {
        return std::make_unique<render::NilEffect>();
    }

        RuntimePaletteHandle createPalette(std::string_view source) const override
    {
        const std::string sourceText(source);
        auto result = ::lw::colors::palettes::Palette<lw::Color>::parseDynamic(sourceText.c_str());
        if (!result)
        {
            result = std::make_unique<lw::colors::palettes::Palette<lw::Color>>(defaultPalette_);
        }

        return result;
    }
};

} // namespace lumalink