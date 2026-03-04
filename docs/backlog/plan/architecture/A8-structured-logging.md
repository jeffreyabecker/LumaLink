# A8 — Structured Logging Plan

## Objective

Define a production-safe structured logging system that provides consistent, machine-parseable telemetry across kernel, modules, control adapters, rendering, and output runtime.

## Scope

- Canonical log schema and severity model.
- Logging API for firmware subsystems.
- Transport/output sinks (serial, in-memory ring buffer, optional HTTP snapshot).
- Correlation across commands, diagnostics, and module activity.
- Redaction and rate-limiting policy for embedded constraints.

## Non-Goals

- Text-only ad hoc logs as the primary operational interface.
- Unbounded log buffering.
- Logging payloads that can expose secrets or credentials.

## Log Event Schema (v1)

```cpp
enum class LogLevel : uint8_t
{
    Trace,
    Debug,
    Info,
    Warn,
    Error,
    Critical,
};

struct LogEvent
{
    uint32_t tsMs;
    LogLevel level;
    std::string_view subsystem;     // "kernel", "render", "http", "serial", "ddp", "module:<name>"
    std::string_view code;          // Stable machine code, e.g. "CFG_PARSE_FAIL"
    std::string_view message;       // Short human summary
    ControlSource source;           // Http, Serial, Ddp, Module
    uint32_t correlationId;         // Align with command/diagnostic events
    std::string_view scope;         // "global", "segment:2", "output:strip0"
};
```

### JSON Representation

```json
{
  "v": 1,
  "ts": 123456,
  "level": "warn",
  "subsystem": "output",
  "code": "SHOW_SKIPPED_BUSY",
  "message": "Output skipped because transport busy",
  "source": "module",
  "correlationId": 88341,
  "scope": "output:main_strip"
}
```

## Logging API

```cpp
class Logger
{
public:
    void log(const LogEvent& evt);

    void trace(std::string_view subsystem, std::string_view code,
               std::string_view message, ControlSource src,
               uint32_t correlationId = 0, std::string_view scope = "global");

    void info(std::string_view subsystem, std::string_view code,
              std::string_view message, ControlSource src,
              uint32_t correlationId = 0, std::string_view scope = "global");

    void error(std::string_view subsystem, std::string_view code,
               std::string_view message, ControlSource src,
               uint32_t correlationId = 0, std::string_view scope = "global");
};
```

## Sink Strategy

1. Primary: bounded ring buffer (in-memory).
2. Secondary: serial stream for live debugging.
3. Optional: snapshot endpoint (`/api/diagnostics/logs`) for web tooling.

### Buffer Constraints

- Fixed capacity (compile-time or config constant).
- On overflow: drop oldest (or lowest severity) with explicit drop counter.
- Expose counters:
  - `logs_total`
  - `logs_dropped`
  - `logs_by_level`

## Redaction and Safety Rules

- Never log secrets, passwords, tokens, full Wi-Fi credentials, or private keys.
- Hash or mask sensitive identifiers where needed.
- Rate limit repeated identical events by `(subsystem, code, scope)` key.
- Promote repeated suppressed events via periodic summary lines.

## Integration Points

- A1 Kernel lifecycle emits phase transitions and startup issues.
- A2 Command bus emits command start/result/failure with correlation ids.
- A3 Output runtime emits busy/skip/reconfigure outcomes.
- A4 Render pipeline emits frame anomalies and effect exceptions.
- A5 Adapters emit parse, validation, and transport errors.
- A7 Modules emit health status and contract registration errors.
- A8 Diagnostics service consumes log metrics for health snapshot.
- A9 CI validates schema stability and key error-path coverage.

## Backlog Breakdown

- A8-L1 Log schema types + serialization helpers.
- A8-L2 Logger core + bounded ring buffer sink.
- A8-L3 Serial sink and log level filtering.
- A8-L4 HTTP/Query snapshot projection for logs.
- A8-L5 Redaction + rate-limit policy implementation.
- A8-L6 Contract tests for correlation id propagation.
- A8-L7 CI schema golden tests and backward-compat checks.

## Acceptance Criteria

- All command failures include correlated log and diagnostic events.
- Log schema is versioned and machine-parseable.
- Log buffering is bounded and exposes drop metrics.
- Sensitive fields are never emitted in plain text.
- Web and serial tooling can retrieve recent logs consistently.
