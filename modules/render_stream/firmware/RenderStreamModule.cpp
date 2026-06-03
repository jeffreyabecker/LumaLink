#include "modules/render_stream/firmware/RenderStreamModule.h"

#include "Logger.h"
#include "module/ServiceRegistry.h"

namespace lumalink::render_stream
{

RenderStreamModule::RenderStreamModule() : Module(ModuleName, false)
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    (void)services;
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{
    (void)services;
    return true;
}

bool RenderStreamModule::start(ServiceRegistry& services)
{
    (void)services;
    return true;
}

void RenderStreamModule::shutdown(ServiceRegistry& services)
{
    (void)services;
}

} // namespace lumalink::render_stream
