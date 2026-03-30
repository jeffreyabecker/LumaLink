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

Recommended lifecycle expansion:

```cpp
struct PhaseTiming
{
     KernelPhase phase;
     uint32_t startedAtMs;
     uint32_t finishedAtMs;
};

struct KernelStartupReport
{
     KernelPhase finalPhase;
     std::vector<StartupIssue> issues;
     std::vector<PhaseTiming> timings;
};

class Kernel
{
public:
     [[nodiscard]] KernelStartupReport startupReport() const;
     [[nodiscard]] bool isDegraded() const;
     [[nodiscard]] bool isFaulted() const;
};
```

## Lifecycle Sequence (Normative)

1. `Constructed`
    - Dependencies injected only.
    - No side effects or hardware access.
2. `Configuring`
    - Read/validate core configuration.
    - Register command/query contracts that do not require runtime resources.
3. `SettingUp`
    - Allocate resources, register routes/endpoints, prepare module state.
    - No background loops or tasks started yet.
4. `Starting`
    - Start services/tasks and transition modules to active runtime.
5. `Running`
    - Normal operation.
6. `Degraded`
    - Runtime continues with non-critical functionality disabled.
7. `Faulted`
    - Critical startup failure; system remains in safe state.

## Transition Guard Rules

- Legal transitions:
  - `Constructed -> Configuring -> SettingUp -> Starting -> Running`
  - `Configuring|SettingUp|Starting -> Faulted`
  - `Running -> Degraded`
- Illegal transitions should return false and emit `StartupIssue` with code `KERNEL_INVALID_PHASE_TRANSITION`.
- `configure()/setup()/begin()` should be idempotent for same-phase re-entry attempts (no duplicated side effects).

## Dependency Wiring Rules

- Core services are explicitly injected; no service locator or global singleton for kernel services.
- Module lifecycle methods must only use services provided by kernel references.
- Service readiness checks run before entering `Starting`.

## Startup Error Taxonomy

Suggested stable error codes for ticket implementation:

- `CFG_LOAD_FAILED`
- `CFG_SCHEMA_INVALID`
- `OUTPUT_DESCRIPTOR_INVALID`
- `MODULE_SETUP_FAILED`
- `TASK_START_FAILED`
- `KERNEL_INVALID_PHASE_TRANSITION`

Each issue should include:

- `subsystem` (`config`, `output`, `module:<name>`, `kernel`)
- `code`
- `message`
- `isCritical`

## Runtime Policies

- Degraded mode policy:
  - Keep render pipeline active where possible.
  - Disable only failed optional modules.
  - Expose degraded reasons via diagnostics query model.
- Faulted mode policy:
  - Do not start render/network tasks if unsafe.
  - Keep minimal diagnostics channel available if possible (serial).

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

## Ticket Seeds (Ready for Tracking)

### A1-T1 Kernel Phase Engine

- Story: Implement explicit kernel phase state machine with guarded transitions.
- Depends on: none.
- Deliverables:
    - `KernelPhase` transition map.
    - Transition guard function.
    - Standard error emission on invalid transition.
- DoD:
    - Unit tests cover legal and illegal transitions.
    - Invalid transitions produce `KERNEL_INVALID_PHASE_TRANSITION`.

### A1-T2 Startup Report and Telemetry

- Story: Capture per-phase timing and startup issues in a queryable startup report.
- Depends on: A1-T1.
- Deliverables:
    - `KernelStartupReport` model.
    - Phase timing capture.
    - Startup issue collection.
- DoD:
    - Report includes final phase, timings, and issue list.
    - CI smoke can assert final phase and zero critical issues.

### A1-T3 Module Criticality and Degraded Mode

- Story: Implement module criticality classification and degraded-mode behavior.
- Depends on: A1-T1.
- Deliverables:
    - Module metadata field `critical`.
    - Degraded transition rules.
    - Diagnostics output for disabled modules.
- DoD:
    - Optional module failure keeps render path alive.
    - Critical module failure transitions to `Faulted`.

### A1-T4 Idempotent Lifecycle Execution

- Story: Ensure `configure()/setup()/begin()` are safe on repeated calls.
- Depends on: A1-T1.
- Deliverables:
    - Re-entry guards per phase.
    - No duplicate task/module start.
- DoD:
    - Repeated invocation does not create duplicate side effects.

### A1-T5 Recovery Feasibility Spike

- Story: Evaluate safe partial recovery (`reconfigure`, selective module restart) without full reboot.
- Depends on: A1-T2, A1-T3.
- Deliverables:
    - Feasibility notes.
    - Proposed command contracts.
    - Risks and rollback strategy.
- DoD:
    - Decision recorded: supported vs deferred.

## Acceptance Criteria

- Repeated boots produce identical phase order and timing envelope.
- Startup failures are diagnosable without debugger attachment.
- Optional module failure does not block rendering path startup.
- CI smoke test captures phase and critical issue state.

## Test Plan (Minimum)

- Unit:
    - Transition guard table tests.
    - Startup issue collection formatting.
- Integration:
    - Boot with failing optional module -> `Degraded`.
    - Boot with failing critical service -> `Faulted`.
- Smoke:
    - Normal boot reaches `Running` with no critical issues.

## Open Decisions

- Whether `Faulted` should still allow limited HTTP diagnostics or serial-only diagnostics.
- Whether degraded mode should permit retrying a failed optional module without a full reboot.
