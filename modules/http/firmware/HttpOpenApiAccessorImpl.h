#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"
#include <string>
#include <unordered_map>
#include <mutex>

namespace PicoLED
{

class HttpOpenApiAccessorImpl : public IHttpOpenApiAccessor
{
  public:
    HttpOpenApiAccessorImpl() = default;
    ~HttpOpenApiAccessorImpl() override = default;

    [[nodiscard]] std::string_view getOpenApiDocument() const noexcept override;

    bool registerPathContribution(const std::string& path,
                                  const std::string& jsonFragment) override;

    bool unregisterPathContribution(const std::string& path) override;

    std::string getComposedOpenApiDocument() const override;

  private:
    mutable std::mutex mtx_;
    std::unordered_map<std::string, std::string> contributions_;
};

} // namespace PicoLED
