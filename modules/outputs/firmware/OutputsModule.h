#pragma once

#include <memory>
#include <vector>

#include "module/Module.h"

namespace lumalink
{

class Logger;
class OutputTypeDescriptor;

class OutputsModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "outputs";

    explicit OutputsModule(Logger& logger);
    ~OutputsModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;

  private:
    Logger& logger_;
    bool registered_ = false;
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors_{};
};

} // namespace lumalink