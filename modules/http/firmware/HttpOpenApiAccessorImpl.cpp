#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include "modules/http/firmware/generated/HttpOpenApiDocument.h"

namespace PicoLED
{

std::string_view HttpOpenApiAccessorImpl::getOpenApiDocument() const noexcept
{
    return HttpOpenApiDocumentJson;
}

} // namespace PicoLED
