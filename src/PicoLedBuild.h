#pragma once

// Canonical build-profile macros. PlatformIO environments should define the
// PICOLED_* selectors directly, while legacy ARDUINO_BUILD/NATIVE_* flags
// remain supported here as a compatibility bridge for older code paths.

#ifndef PICOLED_PLATFORM_ARDUINO
#if defined(ARDUINO_BUILD)
#define PICOLED_PLATFORM_ARDUINO 1
#else
#define PICOLED_PLATFORM_ARDUINO 0
#endif
#endif

#ifndef PICOLED_PLATFORM_NATIVE
#if defined(NATIVE_BUILD)
#define PICOLED_PLATFORM_NATIVE 1
#else
#define PICOLED_PLATFORM_NATIVE 0
#endif
#endif

#if (PICOLED_PLATFORM_ARDUINO + PICOLED_PLATFORM_NATIVE) != 1
#error "Exactly one PicoLED platform macro must be enabled."
#endif

#ifndef PICOLED_ENTRY_ARDUINO
#if defined(ARDUINO_BUILD)
#define PICOLED_ENTRY_ARDUINO 1
#else
#define PICOLED_ENTRY_ARDUINO 0
#endif
#endif

#ifndef PICOLED_ENTRY_NATIVE_APP
#if defined(NATIVE_APP)
#define PICOLED_ENTRY_NATIVE_APP 1
#else
#define PICOLED_ENTRY_NATIVE_APP 0
#endif
#endif

#ifndef PICOLED_ENTRY_NATIVE_TESTS
#if defined(NATIVE_TESTS)
#define PICOLED_ENTRY_NATIVE_TESTS 1
#else
#define PICOLED_ENTRY_NATIVE_TESTS 0
#endif
#endif

#if (PICOLED_ENTRY_ARDUINO + PICOLED_ENTRY_NATIVE_APP + PICOLED_ENTRY_NATIVE_TESTS) != 1
#error "Exactly one PicoLED entry macro must be enabled."
#endif

#ifndef PICOLED_ENABLE_HTTP_OPENAPI
#define PICOLED_ENABLE_HTTP_OPENAPI (1)
#endif
static constexpr bool HttpOpenApiEnabled = PICOLED_ENABLE_HTTP_OPENAPI != 0;
