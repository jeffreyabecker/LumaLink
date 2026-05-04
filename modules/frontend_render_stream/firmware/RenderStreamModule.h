#pragma once

#include <cstdint>
#include <string_view>

#include "Tasks.h"
#include "modules/frontend_render_stream/firmware/RenderStreamController.h"
#include "modules/frontend_render_stream/firmware/RenderStreamState.h"
#include "module/Module.h"
#include <LumaLinkHttp.h>

namespace lumalink
{

class RenderPipeline;

class RenderStreamModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "render-stream";

    RenderStreamModule();
    ~RenderStreamModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    lumalink::render_stream::RenderStreamController controller_;
};

} // namespace lumalink
