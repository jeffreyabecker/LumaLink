#pragma once

// Canonical build-profile macros. PlatformIO environments should define the
// LUMALINK_* selectors directly, while legacy ARDUINO_BUILD/NATIVE_* flags
// remain supported here as a compatibility bridge for older code paths.

#ifndef LUMALINK_PLATFORM_ARDUINO
#if defined(ARDUINO_BUILD)
#define LUMALINK_PLATFORM_ARDUINO 1
#else
#define LUMALINK_PLATFORM_ARDUINO 0
#endif
#endif

#ifndef LUMALINK_PLATFORM_NATIVE
#if defined(NATIVE_BUILD)
#define LUMALINK_PLATFORM_NATIVE 1
#else
#define LUMALINK_PLATFORM_NATIVE 0
#endif
#endif

#if (LUMALINK_PLATFORM_ARDUINO + LUMALINK_PLATFORM_NATIVE) != 1
#error "Exactly one LumaLink platform macro must be enabled."
#endif

#ifndef LUMALINK_ENTRY_ARDUINO
#if defined(ARDUINO_BUILD)
#define LUMALINK_ENTRY_ARDUINO 1
#else
#define LUMALINK_ENTRY_ARDUINO 0
#endif
#endif

#ifndef LUMALINK_ENTRY_NATIVE_APP
#if defined(NATIVE_APP)
#define LUMALINK_ENTRY_NATIVE_APP 1
#else
#define LUMALINK_ENTRY_NATIVE_APP 0
#endif
#endif

#ifndef LUMALINK_ENTRY_NATIVE_TESTS
#if defined(NATIVE_TESTS)
#define LUMALINK_ENTRY_NATIVE_TESTS 1
#else
#define LUMALINK_ENTRY_NATIVE_TESTS 0
#endif
#endif

#if (LUMALINK_ENTRY_ARDUINO + LUMALINK_ENTRY_NATIVE_APP + LUMALINK_ENTRY_NATIVE_TESTS) != 1
#error "Exactly one LumaLink entry macro must be enabled."
#endif

#ifndef LUMALINK_ENABLE_HTTP_OPENAPI
#define LUMALINK_ENABLE_HTTP_OPENAPI (1)
#endif
static constexpr bool HttpOpenApiEnabled = LUMALINK_ENABLE_HTTP_OPENAPI != 0;
