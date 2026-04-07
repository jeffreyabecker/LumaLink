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

class OutputFactory
{
  public:
    explicit OutputFactory(Logger* logger = nullptr);

    [[nodiscard]] bool registerOutputType(OutputTypeDescriptor& descriptor);
    void clearDescriptors();

    [[nodiscard]] const OutputTypeDescriptor* findDescriptor(JsonObjectConst config) const;
    [[nodiscard]] std::optional<MessageDispatchError> validateConfig(JsonObjectConst config) const;
    [[nodiscard]] std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(JsonObjectConst config) const;
    [[nodiscard]] std::string catalogOutputConfigSchema() const;
    [[nodiscard]] std::string catalogOutputReadModelSchema() const;
    [[nodiscard]] std::vector<const OutputTypeDescriptor*> descriptors() const;

  private:
    Logger* logger_ = nullptr;
    std::map<std::string, std::reference_wrapper<OutputTypeDescriptor>> builders_{};
};

} // namespace lumalink