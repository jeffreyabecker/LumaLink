#pragma once

#ifndef LUMALINK_ENABLE_HTTP_OPENAPI
#define LUMALINK_ENABLE_HTTP_OPENAPI (1)
#endif

static constexpr bool HttpOpenApiEnabled = LUMALINK_ENABLE_HTTP_OPENAPI != 0;