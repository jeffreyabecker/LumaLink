#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>

#include <functional>

#include "config/RenderingConfigs.h"

namespace lumalink
{

class Logger;
class ICreateOutputBusses
{
  public:
    virtual ~ICreateOutputBusses() = default;
    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(JsonObjectConst config) const = 0;
};

class IDescribeOutputTypes
{
  public:
    virtual ~IDescribeOutputTypes() = default;
    [[nodiscard]] virtual std::vector<const OutputTypeDescriptor*> descriptors() const = 0;
};

class OutputFactory : public ICreateOutputBusses, public IDescribeOutputTypes
{
  public:
    explicit OutputFactory(Logger* logger = nullptr);

    [[nodiscard]] bool registerOutputType(OutputTypeDescriptor& descriptor);
    void clearDescriptors();

    [[nodiscard]] const OutputTypeDescriptor* findDescriptor(JsonObjectConst config) const;
    [[nodiscard]] std::optional<MessageDispatchError> validateConfig(JsonObjectConst config) const;
    [[nodiscard]] virtual std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(JsonObjectConst config) const override;
    [[nodiscard]] std::vector<const OutputTypeDescriptor*> descriptors() const override;

  private:
    Logger* logger_ = nullptr;
    std::map<std::string, std::reference_wrapper<OutputTypeDescriptor>> builders_{};
};

} // namespace lumalink