#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>

#include <functional>

#include "module/OutputTypeDescriptor.h"

namespace lumalink
{

class Logger;
class ICreateOutputBusses
{
  public:
    virtual ~ICreateOutputBusses() = default;
    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(const OutputDefinition& config) const = 0;
};

class OutputFactory : public ICreateOutputBusses, public IDescribeOutputTypes
{
  public:
    explicit OutputFactory(Logger* logger = nullptr);
    ~OutputFactory() override;

    [[nodiscard]] bool registerOutputType(OutputTypeDescriptor& descriptor);
    void clearDescriptors();

    [[nodiscard]] const OutputTypeDescriptor* findDescriptor(std::string_view type) const;
    [[nodiscard]] virtual std::unique_ptr<lw::IPixelBus<lw::Color>>
    buildBus(const OutputDefinition& config) const override;
    [[nodiscard]] std::vector<const OutputTypeDescriptor*> descriptors() const override;

  private:
    Logger* logger_ = nullptr;
    std::map<std::string, std::reference_wrapper<OutputTypeDescriptor>> builders_{};
};

} // namespace lumalink