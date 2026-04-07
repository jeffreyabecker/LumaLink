#pragma once

#include <memory>
#include <vector>

#include "module/Module.h"

namespace LumaLink
{

class OutputTypeDescriptor;

class OutputsModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "outputs";

    OutputsModule();
    ~OutputsModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;

  private:
    bool registered_ = false;
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors_{};
};

} // namespace LumaLink