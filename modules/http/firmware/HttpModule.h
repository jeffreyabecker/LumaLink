#pragma once

#include <cstdint>

#include "module/Module.h"

namespace PicoLED
{

class Logger;
class Tasks;
class ITransportFactory;

class HttpModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "http";

    HttpModule();

    bool initialize(ServiceRegistry& services) override;
    bool configure(ServiceRegistry& services) override;
    bool start(ServiceRegistry& services) override;
    void shutdown(ServiceRegistry& services) override;

  private:
    void refreshDependencies(ServiceRegistry& services);
    void publishServices(ServiceRegistry& services) const;

    Logger* logger_ = nullptr;
    ITransportFactory* transportFactory_ = nullptr;
    Tasks* tasks_ = nullptr;
    uint16_t* listenPort_ = nullptr;
};

} // namespace PicoLED