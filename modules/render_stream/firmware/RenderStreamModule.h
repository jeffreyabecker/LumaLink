#pragma once

#include "module/Module.h"

namespace lumalink::render_stream
{

class RenderStreamModule : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "render.stream";

    RenderStreamModule();
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;
};

} // namespace lumalink::render_stream
