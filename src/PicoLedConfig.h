#pragma once

#include <cstdint>

#ifndef PICOLED_PROJECT_NAME
#define PICOLED_PROJECT_NAME "PicoLED"
#endif
static constexpr const char *ProjectName = PICOLED_PROJECT_NAME;

#ifndef PICOLED_PROJECT_VERSION
#define PICOLED_PROJECT_VERSION "0.1.0"
#endif
static constexpr const char *ProjectVersion = PICOLED_PROJECT_VERSION;

#ifndef PICOLED_BOOT_LOG_SINK
#define PICOLED_BOOT_LOG_SINK 1
#endif
static constexpr uint8_t BootLogSink = PICOLED_BOOT_LOG_SINK;
