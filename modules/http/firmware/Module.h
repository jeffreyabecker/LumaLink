#pragma once

#include <string_view>

#include "module/Module.h"

namespace lumalink
{

class Logger;
class TaskContext;

} // namespace lumalink

namespace lumalink::http::server
{

class HttpServerBase;

} // namespace lumalink::http::server

namespace lumalink::module::http
{

class Module : public lumalink::Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    explicit Module(lumalink::Logger& logger);
    ~Module() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    void publishServices(ServiceRegistry& services);
    void serviceServer(lumalink::TaskContext& taskContext, lumalink::http::server::HttpServerBase& server);
};

} // namespace lumalink::module::http
