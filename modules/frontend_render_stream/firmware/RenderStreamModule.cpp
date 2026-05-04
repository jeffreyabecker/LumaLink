#include "modules/frontend_render_stream/firmware/RenderStreamModule.h"

#include <ArduinoJson.h>
#include <LumaLinkHttp.h>
#include "modules/http/firmware/Common.h"
#include "modules/http/firmware/ServiceTags.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include <lumalink/http/websocket/WebSocketContext.h>

#include "LumaLinkBuild.h"

#include "render/RenderPipeline.h"
#include "RenderStreamController.h"

namespace lumalink
{

namespace
{

constexpr std::string_view RenderStreamPath = "/api/ws/render-state";
constexpr std::string_view RenderStreamTaskName = "render-stream.broadcast";
constexpr std::string_view RenderStreamTaskOwner = "render-stream";
constexpr uint32_t RenderStreamTaskStackSize = 4096;
constexpr uint32_t RenderStreamTaskPriority = 2;


} // namespace

RenderStreamModule::RenderStreamModule() : Module(ModuleName, false)
{
}

RenderStreamModule::~RenderStreamModule() = default;

bool RenderStreamModule::initialize(ServiceRegistry& services)
{
    return true;
}

bool RenderStreamModule::configure(ServiceRegistry& services)
{

    auto* httpConfig_ = services.find<lumalink::http::server::WebServerConfig>(service_tags::HttpServerConfig);
    if (httpConfig_ == nullptr)
    {
        return false;
    }

    httpConfig_->on<lumalink::http::handlers::GetRequest>(
                    RenderStreamPath.data(),
                    lumalink::module::http::WithoutParams{
                        [this](lumalink::http::core::HttpRequestContext& context)
                        { return controller_.handleWebSocketUpgrade(context); }})
        .allowMethods("GET");

    return true;
}

bool RenderStreamModule::start(ServiceRegistry& services)
{

    // Inline registerRenderCallback
    auto* renderPipeline = services.find<RenderPipeline>(service_tags::RenderPipeline);
    if (renderPipeline == nullptr)
    {
        return false;
    }

    bool callbackRegistered_ = renderPipeline->registerPostRenderCallback(
        std::string(ModuleName), [this](const RenderPipeline& pipeline) { controller_.captureSnapshot(pipeline); });

    if (!callbackRegistered_)
    {
        return false;
    }
    auto* tasks_ = services.find<Tasks>(service_tags::Tasks);
    if (tasks_ == nullptr)
    {
        return false;
    }

    const bool registered = tasks_->registerTask(
        std::string(RenderStreamTaskName), std::string(RenderStreamTaskOwner),
        [this](TaskContext& taskContext)
        {
            while (!taskContext.stopRequested())
            {
                controller_.broadcastLoop();
                taskContext.delayMs(lumalink::render_stream::RenderStreamBufferSize * (1000 / 30));
            }
        },
        RenderStreamTaskStackSize, RenderStreamTaskPriority, KernelTaskCore::Core0);

    return registered;
}

void RenderStreamModule::shutdown(ServiceRegistry&)
{
}

} // namespace lumalink
