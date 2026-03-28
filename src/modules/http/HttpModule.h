#pragma once

#include <memory>

#include "module/Module.h"

namespace HttpServerAdvanced
{
class HttpServerBase;
}

namespace PicoLED
{

class Logger;

class HttpModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    HttpModule();
    ~HttpModule() override;

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services);
    void run() override;

  private:
    bool configureRoutes();

    ITransportFactory* transportFactory_ = nullptr;
    Logger* logger_ = nullptr;
    std::unique_ptr<HttpServerAdvanced::HttpServerBase> server_{};
    bool started_ = false;
};

} // namespace PicoLED