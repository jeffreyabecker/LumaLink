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

#ifndef PICOLED_ENTRY_NATIVE_SIMULATOR
#if defined(NATIVE_SIMULATOR)
#define PICOLED_ENTRY_NATIVE_SIMULATOR 1
#else
#define PICOLED_ENTRY_NATIVE_SIMULATOR 0
#endif
#endif

#ifndef PICOLED_ENTRY_NATIVE_TESTS
#if defined(NATIVE_TESTS)
#define PICOLED_ENTRY_NATIVE_TESTS 1
#else
#define PICOLED_ENTRY_NATIVE_TESTS 0
#endif
#endif

#if (PICOLED_ENTRY_ARDUINO + PICOLED_ENTRY_NATIVE_APP + PICOLED_ENTRY_NATIVE_SIMULATOR + PICOLED_ENTRY_NATIVE_TESTS) != 1
#error "Exactly one PicoLED entry macro must be enabled."
#endif

#ifndef PICOLED_RUNTIME_FREERTOS
#if PICOLED_PLATFORM_ARDUINO
#define PICOLED_RUNTIME_FREERTOS 1
#else
#define PICOLED_RUNTIME_FREERTOS 0
#endif
#endif

#ifndef PICOLED_RUNTIME_HOST
#if PICOLED_PLATFORM_NATIVE
#define PICOLED_RUNTIME_HOST 1
#else
#define PICOLED_RUNTIME_HOST 0
#endif
#endif

#if (PICOLED_RUNTIME_FREERTOS + PICOLED_RUNTIME_HOST) != 1
#error "Exactly one PicoLED runtime macro must be enabled."
#endif

// Built-in module gates. Set these from PlatformIO build flags to exclude
// modules from the compiled registry without editing ModuleRegistry.h.
#ifndef PICOLED_ENABLE_MODULE_BOOT
#define PICOLED_ENABLE_MODULE_BOOT 1
#endif

#ifndef PICOLED_ENABLE_MODULE_EFFECTS_CORE
#define PICOLED_ENABLE_MODULE_EFFECTS_CORE 1
#endif

#ifndef PICOLED_ENABLE_MODULE_FIRE
#define PICOLED_ENABLE_MODULE_FIRE 1
#endif

#ifndef PICOLED_ENABLE_MODULE_SERIAL_CONTROL
#define PICOLED_ENABLE_MODULE_SERIAL_CONTROL 1
#endif