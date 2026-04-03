#pragma once

#include "modules/http/firmware/HttpOpenApiAccessor.h"

namespace PicoLED
{

class HttpOpenApiAccessorImpl : public IHttpOpenApiAccessor
{
  public:
    HttpOpenApiAccessorImpl() = default;
    ~HttpOpenApiAccessorImpl() override = default;

    [[nodiscard]] std::string_view getOpenApiDocument() const noexcept override;
};

} // namespace PicoLED
