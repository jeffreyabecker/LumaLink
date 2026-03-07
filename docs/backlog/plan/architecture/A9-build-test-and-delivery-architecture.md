# A9 — Build, Test, and Delivery Architecture

## Objective

Ensure architecture correctness is continuously verified through reproducible builds, conformance tests, and release gating.

## Scope

- Firmware/web build reproducibility.
- PlatformIO as the single build orchestration entrypoint for all build lanes.
- Architecture conformance checks.
- Cross-interface parity tests.
- Host-executed unit/integration tests via PlatformIO `native` target.
- Unity-based test authoring and execution model.
- Release smoke and regression workflows.

## Required Capabilities

1. Deterministic build outputs for firmware and web artifacts.
2. Automated checks for core architecture invariants.
3. Interface parity test suite for REST/Serial/DDP.
4. Golden-schema verification for metadata contracts.
5. Release pipeline smoke test on representative hardware profile.
6. Fast host test lane using `pio test -e native` for deterministic pre-hardware feedback.
7. Unity test framework adoption for firmware-domain unit and component tests.
8. CI and local build automation execute through PlatformIO commands only.

## Conformance Invariants

- Adapters do not mutate state outside command handlers.
- Queries are side-effect free.
- Render mutable state owned by render task.
- Effect descriptor metadata includes required compatibility fields.
- Output descriptors validate before runtime swap.
- Native-lane tests must avoid direct hardware dependencies (GPIO, Wi-Fi radio, timing peripherals) unless mocked.
- Build/test pipelines do not bypass PlatformIO with ad hoc compiler invocations.

## PlatformIO Build Orchestration Policy

PlatformIO is the authoritative entrypoint for builds in local development and CI.

Policy rules:

- Firmware builds run via PlatformIO environments (for example `pio run -e pico2w`, `pio run -e native`).
- Test execution runs via PlatformIO (`pio test ...`) and Unity-based suites under `test/`.
- File-system/web artifact packaging for firmware delivery is triggered by PlatformIO targets/scripts, not standalone CI steps.
- CI may invoke helper scripts only through PlatformIO-managed tasks/hooks.

Standard command set (baseline):

- `pio run -e pico2w`
- `pio run -e native`
- `pio test -e native`
- `pio test -e pico2w -f test_smoke`

## PlatformIO Native + Unity Strategy

Test lanes:

1. `native` lane (host): fast Unity unit/component tests and parity/conformance subsets.
2. `pico2w` lane (hardware/firmware): build validation and smoke/integration tests.

PlatformIO environment contract:

- Define and maintain a dedicated native test environment (for example, `[env:native]`) in `pio/*.ini` composition.
- Define and maintain all supported build/test environments in `pio/*.ini` composition with shared flags in `pio/common.ini`.
- Native env should compile core architecture services (A2/A3/A4/A5/A7/A8 contracts) with host-safe shims.
- Keep source compatibility between `native` and `pico2w` paths; isolate platform-specific code behind adapters.

Unity usage contract:

- Author tests under `test/` with Unity macros (`TEST_ASSERT_*`) as primary assertion API.
- Prefer deterministic fixtures and fake clocks over sleep/time-dependent assertions.
- Organize by architecture section where practical (e.g., `test/a2_*`, `test/a3_*`, `test/a8_*`).

Execution examples:

- Native full suite: `pio test -e native`
- Native targeted suite: `pio test -e native -f test_a2_commands`
- Device smoke lane: `pio test -e pico2w -f test_smoke`

## Parity Test Contract (Architecture-Level)

Each parity case should define:

- operation identity (`name`, command/query id),
- transport coverage (REST, Serial, DDP; plus module-hosted adapters when applicable),
- expected result parity (status class, stable error code, and response envelope shape),
- expected state parity (same committed state and read-model projection),
- correlation and diagnostics expectations (event emitted with source + correlation id).

Execution expectations:

- Run parity cases in the `native` lane first for fast feedback.
- Re-run a representative subset on device targets for transport/runtime confirmation.
- Treat mismatched status/error/state across transports as a conformance failure.

Minimal Unity test shape (illustrative):

```cpp
#include <unity.h>

void test_command_handler_rejects_invalid_payload()
{
    // Arrange/Act
    const bool ok = false;

    // Assert
    TEST_ASSERT_FALSE(ok);
}

int main(int argc, char** argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_command_handler_rejects_invalid_payload);
    return UNITY_END();
}
```

## Integration Contracts

- A9 validates contracts produced by A2/A3/A4/A5/A7/A8.
- A9 consumes health and diagnostics schemas from A8 for CI assertions.
- A9 reports release readiness back to roadmap milestones.
- A9 runs A2/A5 parity checks first on `native`, then confirms selected cases on device targets.
- A9 verifies A8 schema compatibility and correlation behavior in `native` CI prior to hardware smoke.
- A9 build scripts and CI templates standardize on PlatformIO invocations as the only build/test entrypoint.

## Backlog Breakdown

- A9.1 CI workflow segmentation (lint/build/unit/integration/conformance).
- A9.2 Interface parity runner and golden test cases.
- A9.3 Metadata schema golden snapshots.
- A9.4 Hardware smoke pipeline (`boot -> render -> show -> diagnostics`).
- A9.5 Release gate policy and failure triage template.
- A9.6 PlatformIO native environment wiring + host-safe dependency shims.
- A9.7 Unity test utilities/fixtures and section-based suite organization.
- A9.8 Native parity/conformance CI gate before device smoke stage.
- A9.9 PlatformIO-only CI/build command policy and template updates.

## Acceptance Criteria

- PR pipeline blocks merges on conformance violations.
- PR pipeline runs and passes `pio test -e native` (Unity suites) before merge.
- PR and release pipelines use PlatformIO as the sole build/test orchestration entrypoint.
- Parity suite covers all core control operations.
- Release candidate requires green smoke results and schema compatibility checks.
- Build artifacts are reproducible across CI reruns under same revision.
