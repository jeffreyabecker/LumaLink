# A1 — Kernel Composition and Lifecycle

## Objective

Define deterministic system composition, startup sequencing, and runtime ownership so all other sections (A2–A9) have stable dependencies.

## Scope

- Kernel service construction and dependency wiring.
- Module lifecycle sequencing (`configure` → `setup` → `begin` → `loop`).
- Startup fault handling and degraded-mode operation.
- Lifecycle telemetry used by diagnostics and CI.

## Required Capabilities

1. Deterministic startup state machine with explicit phases.
2. No global mutable state and no hidden singleton ownership.
3. Service initialization validation with actionable error codes.
4. Module failure isolation policy (critical vs optional modules).
5. Idempotent lifecycle transitions (safe restart/reconfigure where applicable).

## Core Interfaces

```cpp
enum class KernelPhase : uint8_t
{
    Constructed,
    Configuring,
    SettingUp,
    Starting,
    Running,
    Degraded,
    Faulted,
};

struct StartupIssue
{
    std::string_view subsystem;
    std::string_view code;
    std::string_view message;
    bool isCritical;
};

class Kernel
{
public:
    Kernel(ConfigurationManager& config,
           ModuleManager& modules,
           OutputManager& outputs,
           EffectManager& effects,
           PaletteManager& palettes,
           RenderPipeline& rendering);

    bool configure();
    bool setup();
    bool begin();
    void loop();

    [[nodiscard]] KernelPhase phase() const;
    [[nodiscard]] std::span<const StartupIssue> startupIssues() const;
};
```

## Integration Contracts

- A1→A2: inject references for command/query handler registration after `configure()`.
- A1→A7: modules may register contracts in `setup()`, but no runtime side effects until `begin()`.
- A1→A8: publish phase transitions and startup timing metrics.
- A1→A9: CI smoke test asserts successful transition to `Running`.

## Failure Model

- Critical service failure (`ConfigurationManager`, `OutputManager`): transition to `Faulted`.
- Optional module failure (`MQTT`, non-essential integrations): continue in `Degraded` with event log.
- Any phase failure must emit `StartupIssue` entries and a stable error code.

## Backlog Breakdown

- A1.1 Kernel phase enum + guarded transition logic.
- A1.2 Startup dependency validator (`validateWiring()`).
- A1.3 Module criticality policy and degraded mode behavior.
- A1.4 Startup metrics (`phase durations`, `issue count`) export.
- A1.5 Recovery command (`reconfigure/restart modules`) feasibility spike.

## Acceptance Criteria

- Repeated boots produce identical phase order and timing envelope.
- Startup failures are diagnosable without debugger attachment.
- Optional module failure does not block rendering path startup.
- CI smoke test captures phase and critical issue state.
