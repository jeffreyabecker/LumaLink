# A8 — Observability, Diagnostics, and Operational Safety

## Objective

Provide first-class visibility into control, rendering, and output behavior so failures are diagnosable in-field and regressions are caught early.

## Scope

- Structured diagnostics event model.
- Structured logging schema, sink strategy, and retention policy.
- Metrics for command handling, render loop, outputs, and adapters.
- Health snapshot read models.
- Fault taxonomy and fallback behavior.

## Required Capabilities

1. Structured diagnostics events with correlation IDs and source tagging.
2. Bounded in-memory event retention with drop accounting.
3. Health snapshot endpoint/query for system and module status.
4. Metrics covering latency, errors, skips, and throughput.
5. Standard fault classes for actionable alerting.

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

class DiagnosticsService
{
public:
    void publish(const DiagnosticEvent& evt);
    void snapshot(JsonObject out) const;
    [[nodiscard]] uint32_t droppedEventCount() const;
};
```

## Metrics Contract (Minimum)

- Control: command rate, median/p95 latency, validation failures.
- Render: frame time, skipped frame count, measured FPS.
- Output: busy count, show latency, dropped show attempts.
- Adapter: parse errors, transport disconnects, queue depth.

## Integration Contracts

- A8 consumes events from A1/A2/A3/A4/A5/A7.
- A8 exposes read models to A5 (APIs/commands) and A6 (UX surfaces).
- A8 supports A9 CI by exporting machine-verifiable health snapshots.

Detailed structured logging design is tracked in [A8-structured-logging.md](A8-structured-logging.md).

## Backlog Breakdown

- A8.1 Diagnostics service + bounded event buffer.
- A8.2 Metrics collectors for control/render/output/adapters.
- A8.3 Health snapshot schema and endpoint/query.
- A8.4 Fault taxonomy mapping and standard code registry.
- A8.5 Stress test for event storm/drop behavior.
- A8.6 Structured logging implementation (schema, sinks, redaction, and rate limiting).

## Acceptance Criteria

- Every failed command generates a diagnostics event with correlation id.
- Health snapshot is available over REST and serial query command.
- Event retention remains bounded under stress and reports dropped count.
- Operational dashboards can derive status from documented schema.
