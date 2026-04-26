#pragma once

#include <cstdint>

#ifndef LUMALINK_PROJECT_NAME
#define LUMALINK_PROJECT_NAME "LumaLink"
#endif
static constexpr const char* ProjectName = LUMALINK_PROJECT_NAME;

#ifndef LUMALINK_PROJECT_VERSION
#define LUMALINK_PROJECT_VERSION "0.1.0"
#endif
static constexpr const char* ProjectVersion = LUMALINK_PROJECT_VERSION;

#ifndef LUMALINK_DEVICE_NAME
#define LUMALINK_DEVICE_NAME "lumalink"
#endif
static constexpr const char* DeviceName = LUMALINK_DEVICE_NAME;

#ifndef LUMALINK_DEVICE_VERSION
#define LUMALINK_DEVICE_VERSION LUMALINK_PROJECT_VERSION
#endif
static constexpr const char* DeviceVersion = LUMALINK_DEVICE_VERSION;

#ifndef LUMALINK_BOOT_LOG_SINK
#define LUMALINK_BOOT_LOG_SINK 1
#endif
static constexpr uint8_t BootLogSink = LUMALINK_BOOT_LOG_SINK;

#ifndef LUMALINK_LOG_MIN_LEVEL
#define LUMALINK_LOG_MIN_LEVEL 6 // Off — override via LUMALINK_LOG_MIN_LEVEL env var at CMake configure time
#endif

// Leaf directory name used as the runtime data root in foreground (dev) mode.
// Override to point the app at a different data directory without changing the working directory.
#ifndef LUMALINK_APP_RUNTIME_DATA_DIR
#define LUMALINK_APP_RUNTIME_DATA_DIR ".app_runtime_data"
#endif
static constexpr const char* AppRuntimeDataDir = LUMALINK_APP_RUNTIME_DATA_DIR;

#ifndef LUMALINK_RENDER_TICK_PERIOD_MS
#define LUMALINK_RENDER_TICK_PERIOD_MS (33U)
#endif

#ifndef LUMALINK_RENDER_COMMAND_QUEUE_DEPTH
#define LUMALINK_RENDER_COMMAND_QUEUE_DEPTH 32
#endif

// Set to 1 to enable trace-level per-frame rendered segment pixel hex dumps in RenderFrameRenderer.
// Extremely verbose — intended only for short diagnostic sessions on small strip counts.
#ifndef LUMALINK_TRACE_RENDER_FRAME
#define LUMALINK_TRACE_RENDER_FRAME 0 // override via LUMALINK_TRACE_RENDER_FRAME env var at CMake configure time
#endif
static constexpr bool TraceRenderFrame = LUMALINK_TRACE_RENDER_FRAME != 0;

namespace lumalink::render
{

static constexpr uint32_t RenderTickPeriodMs = LUMALINK_RENDER_TICK_PERIOD_MS;

} // namespace lumalink::render

namespace lumalink
{

enum class LogLevel : uint8_t;

static constexpr LogLevel CompileTimeLogMinLevel = static_cast<LogLevel>(LUMALINK_LOG_MIN_LEVEL);

static constexpr std::size_t RenderCommandQueueDepth = LUMALINK_RENDER_COMMAND_QUEUE_DEPTH;

} // namespace lumalink
