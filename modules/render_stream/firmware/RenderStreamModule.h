#pragma once

#include <cstdint>

#include "module/Module.h"

namespace lumalink
{

class RenderPipeline;
} // namespace lumalink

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

  private:
    void broadcastFrame(const RenderPipeline& pipeline);

    RenderPipeline* pipeline_ = nullptr;
    bool shutdownRequested_ = false;
};

} // namespace lumalink::render_stream
