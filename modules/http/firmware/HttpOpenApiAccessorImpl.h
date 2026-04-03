#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include <string>
#include <unordered_map>
#include <mutex>
#include <ArduinoJson.h>

namespace PicoLED
{

class HttpOpenApiAccessorImpl : public IHttpOpenApiAccessor
{
  public:
    HttpOpenApiAccessorImpl() = default;
    ~HttpOpenApiAccessorImpl() override = default;

    [[nodiscard]] std::string_view getOpenApiDocument() const noexcept override;

    bool registerPathContribution(const std::string& path, const std::string& jsonFragment) override;

    bool unregisterPathContribution(const std::string& path) override;

    std::string getComposedOpenApiDocument() const override;

    bool registerRoute(const std::string& route, const JsonDocument& doc) override;

    bool registerComponent(const std::string& name, const JsonDocument& doc) override;

  private:
    mutable std::mutex mtx_;
    std::unordered_map<std::string, std::string> contributions_;
};

} // namespace PicoLED
