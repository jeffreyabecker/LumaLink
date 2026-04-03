#pragma once

#include <string_view>

namespace PicoLED
{

class IHttpOpenApiAccessor
{
  public:
    virtual ~IHttpOpenApiAccessor() = default;

    // Returns a view over the emitted OpenAPI document JSON text.
    // Implementations must ensure the returned view remains valid for the caller's use.
    [[nodiscard]] virtual std::string_view getOpenApiDocument() const noexcept = 0;
};

} // namespace PicoLED
