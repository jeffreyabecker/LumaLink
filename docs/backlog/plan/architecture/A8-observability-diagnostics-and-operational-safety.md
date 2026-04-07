# A8 — Observability, Diagnostics, and Operational Safety

## Objective

Provide first-class visibility into control, rendering, and output behavior so failures are diagnosable in-field and regressions are caught early.

## Scope

- Structured diagnostics event model.
- Structured logging schema, sink strategy, and retention policy.
- Metrics for command handling, render loop, outputs, and adapters.
- Health snapshot read models.
- Fault taxonomy and fallback behavior.
- Observability configuration model (compile-time defaults + runtime overrides).
- Multicore and future multiprocess event-handoff considerations.

## Non-Goals

- Text-only ad hoc logs as the primary operational interface.
- Unbounded buffering of diagnostics or logs.
- Logging payloads that expose secrets or credentials.

## Required Capabilities

1. Structured diagnostics events with correlation IDs and source tagging.
2. Bounded in-memory event retention with drop accounting.
3. Health snapshot endpoint/query for system and module status.
4. Metrics covering latency, errors, skips, and throughput.
5. Standard fault classes for actionable alerting.
6. Versioned structured log schema with machine-parseable output.
7. Log sinks for bounded in-memory retention and serial streaming.
8. Redaction and rate-limiting policy for embedded constraints.
9. Runtime-configurable observability levels and retention budgets.
10. Core-aware diagnostics and logging behavior with deterministic cross-core ordering.

## Core Interfaces

```cpp
enum class FaultClass : uint8_t
{
    Validation,
    Transport,
    Runtime,
    Resource,
    Configuration,
};

struct DiagnosticEvent
{
    uint32_t timestampMs;
    std::string_view subsystem;
    std::string_view code;
    std::string_view message;
    FaultClass faultClass;
    ControlSource source;
    uint32_t correlationId;
};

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
    uint32_t correlationId;
    LogLevel level;
    std::string message;
    std::optional<std::string> scope; // e.g. "global", "segment:2", "output:strip0"
    uint32_t tsMs;
};

class DiagnosticsService
{
public:
    void publish(const DiagnosticEvent& evt);
    void snapshot(JsonObject out) const;
    [[nodiscard]] uint32_t droppedEventCount() const;
};

class Logger
{
public:
    void log(const LogEvent& evt);

    void trace(std::string message,
               std::optional<std::string> scope = std::nullopt);

    void info(std::string message,
              std::optional<std::string> scope = std::nullopt);

    void error(std::string message,
               std::optional<std::string> scope = std::nullopt);
};
```

Design notes:

- `LogEvent` owns string payloads so entries remain valid after buffering or async sink processing.
- Correlation IDs are assigned by the logger/diagnostics pipeline (request-context propagation or monotonic allocator).

## Configuration Model

Observability should support both compile-time safety defaults and runtime tuning.

```cpp
struct ObservabilityConfig
{
    LogLevel minLogLevel = LogLevel::Info;
    uint16_t logRingCapacity = 512;
    uint16_t diagnosticRingCapacity = 256;
    bool serialLogSinkEnabled = true;
    bool queryLogSnapshotEnabled = true;
    bool rateLimitEnabled = true;
    uint16_t rateLimitBurst = 32;
    uint16_t rateLimitWindowMs = 1000;
    bool includeDebugScopes = false;
};
```

Recommended source layering:

1. Compile-time defaults (`LUMALINK_*` macro hooks).
2. Persisted config (`cfg.json` / module config slices).
3. Safe runtime overrides through CQRS commands.

Configuration safety rules:

- Capacity changes are applied at reconfigure boundaries to avoid invalidating in-flight readers.
- If invalid config is submitted, reject with stable validation codes (`OBS_CONFIG_INVALID`, `OBS_RATE_LIMIT_INVALID`).
- Runtime overrides must be reflected in health snapshot fields for operator visibility.

## Structured Logging Contract (v1)

### JSON Representation

```json
{
  "v": 1,
  "correlationId": 88341,
  "ts": 123456,
  "level": "warn",
  "message": "Output skipped because transport busy",
  "scope": "output:main_strip"
}
```

### Sink Strategy

1. Primary: bounded in-memory ring buffer.
2. Secondary: serial stream for live debugging.
3. Optional: snapshot/query projection for web tooling (`/api/diagnostics/logs`).

### Buffer Constraints

- Fixed capacity (compile-time or config constant).
- On overflow, drop policy must be deterministic and accounted for.
- Expose at minimum: `logs_total`, `logs_dropped`, `logs_by_level`.

### Redaction and Rate Limiting Rules

- Never log secrets, passwords, tokens, full Wi-Fi credentials, or private keys.
- Hash or mask sensitive identifiers where needed.
- Rate-limit repeated identical events by `(subsystem, code, scope)` key.
- Surface periodic summary events for suppressed duplicates.

## Metrics Contract (Minimum)

- Control: command rate, median/p95 latency, validation failures.
- Render: frame time, skipped frame count, measured FPS.
- Output: busy count, show latency, dropped show attempts.
- Adapter: parse errors, transport disconnects, queue depth.
- Logging: total log events, dropped logs, per-level counts, suppression count.
- Cross-core: command commit vs render-apply lag (`stateVersionLag`), handoff queue depth, queue overflow count.

## Multicore / Multiprocess Considerations

Current PicoLED operating model is dual-core (A2/A3):

- Core 0: control adapters, CQRS mutations, config persistence, diagnostics query projection.
- Core 1: render loop, output show cycle, render-path anomaly reporting.

Core-affine observability rules:

- Producers emit on their owning core; aggregation and snapshot materialization occur on Core 0.
- Cross-core transport uses bounded lock-free queues or equivalent deterministic handoff.
- If handoff queues overflow, increment counters and emit summarized overflow diagnostics.
- Event ordering guarantee is per-correlation-id logical order, not global timestamp total order.

Timebase/correlation rules:

- `timestampMs` and `tsMs` must come from a shared monotonic clock source.
- Correlation IDs are generated once at ingress (usually Core 0) and propagated to Core 1 render/output events.
- Health snapshot should include both `committedStateVersion` and `renderAppliedStateVersion`.

Future multiprocess-hosted environments (simulator/gateway) should preserve the same contracts:

- Process-local buffers remain bounded.
- Inter-process forwarding is best-effort with drop accounting.
- Schema and redaction rules remain identical to embedded targets.

## Integration Contracts

- A8 consumes events from A1/A2/A3/A4/A5/A7.
- A8 exposes read models to A5 (APIs/commands) and A6 (UX surfaces).
- A8 supports A9 CI by exporting machine-verifiable health snapshots.
- A1 emits lifecycle transitions/startup faults into diagnostics and logging.
- A2 emits command start/result/failure with correlation IDs.
- A3 emits output busy/skip/reconfigure outcomes.
- A4 emits frame anomalies and effect errors.
- A5 emits parse/validation/transport failures.
- A7 emits module health and contract registration faults.
- A2/A3 version telemetry feeds `stateVersionLag` and apply-latency diagnostics.

## Backlog Breakdown

- A8.1 Diagnostics service + bounded event buffer.
- A8.2 Metrics collectors for control/render/output/adapters.
- A8.3 Health snapshot schema and endpoint/query.
- A8.4 Fault taxonomy mapping and standard code registry.
- A8.5 Stress test for event storm/drop behavior.
- A8.6 Log schema types + serialization helpers.
- A8.7 Logger core + bounded ring buffer sink.
- A8.8 Serial sink and log-level filtering.
- A8.9 Log snapshot projection for web/query consumers.
- A8.10 Redaction + rate-limiting policy implementation.
- A8.11 Contract tests for correlation-id propagation.
- A8.12 CI schema golden tests and backward-compat checks.
- A8.13 Observability configuration schema + validation and CQRS update commands.
- A8.14 Cross-core event handoff stress tests (ordering, overflow accounting, lag bounds).

## Acceptance Criteria

- Every failed command generates a diagnostics event with correlation id.
- Health snapshot is available over REST and serial query command.
- Event retention remains bounded under stress and reports dropped count.
- Log schema is versioned and machine-parseable.
- Log buffering is bounded and exposes drop metrics.
- Sensitive fields are never emitted in plain text.
- Operational dashboards and tools can derive status from documented schemas.
- Observability config can be changed safely at runtime with deterministic validation behavior.
- Cross-core observability reports queue pressure and committed-vs-applied state lag.
