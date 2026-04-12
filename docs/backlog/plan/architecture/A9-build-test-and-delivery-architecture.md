# A9 — Build, Test, and Delivery Architecture

## Objective

Ensure architecture correctness is continuously verified through reproducible builds, conformance tests, and release gating.

## Scope

- Firmware/web build reproducibility.
- CMake-first build orchestration for native validation and reproducible local or CI build lanes.
- Architecture conformance checks.
- Cross-interface parity tests.
- Host-executed unit or integration tests via native CMake targets.
- Unity-based test authoring and execution model.
- Release smoke and regression workflows.

## Required Capabilities

1. Deterministic build outputs for firmware and web artifacts.
2. Automated checks for core architecture invariants.
3. Interface parity test suite for REST/Serial/DDP.
4. Golden-schema verification for metadata contracts.
5. Release pipeline smoke test on representative hardware profile.
6. Fast host test lane using native CMake or `ctest` execution for deterministic pre-hardware feedback.
7. Unity test framework adoption for firmware-domain unit and component tests.
8. CI and local build automation execute through documented build targets and scripts only.

## Conformance Invariants

- Adapters do not mutate state outside command handlers.
- Queries are side-effect free.
- Render mutable state owned by render task.
- Effect descriptor metadata includes required compatibility fields.
- Output descriptors validate before runtime swap.
- Native-lane tests must avoid direct hardware dependencies (GPIO, Wi-Fi radio, timing peripherals) unless mocked.
- Build or test pipelines do not bypass the documented build system with ad hoc compiler invocations.

## Build Orchestration Policy

The documented build system is the authoritative entrypoint for builds in local development and CI.

Policy rules:

- Native builds run via documented CMake presets and targets.
- Test execution runs via native test targets and `ctest`, alongside Unity-based suites under `test/` where applicable.
- File-system or web artifact packaging for firmware delivery is triggered by documented build targets or scripts, not by undocumented standalone CI steps.
- CI may invoke helper scripts only through documented build tasks or scripts.

Standard command set (baseline):

- configure with the named native preset
- build the required native targets
- run `ctest` for native verification
- run any documented device smoke lane separately when hardware validation is required

## Native + Unity Strategy

Test lanes:

1. native lane (host): fast Unity unit or component tests and parity or conformance subsets.
2. device lane (hardware or firmware): build validation and smoke or integration tests.

Build target contract:

- Define and maintain a dedicated native test target in the primary build system.
- Define and maintain supported build or test targets with shared compile definitions and include-path policy.
- Native targets should compile core architecture services (A2/A3/A4/A5/A7/A8 contracts) with host-safe shims.
- Keep source compatibility between native and device paths; isolate platform-specific code behind adapters.

Unity usage contract:

- Author tests under `test/` with Unity macros (`TEST_ASSERT_*`) as primary assertion API.
- Prefer deterministic fixtures and fake clocks over sleep/time-dependent assertions.
- Organize by architecture section where practical (e.g., `test/a2_*`, `test/a3_*`, `test/a8_*`).

Execution examples:

- Native full suite: run the full native test target set via `ctest`
- Native targeted suite: run a named native suite or filtered test subset
- Device smoke lane: run the documented device smoke target or workflow

## Parity Test Contract (Architecture-Level)

Each parity case should define:

- operation identity (`name`, command/query id),
- transport coverage (REST, Serial, DDP; plus module-hosted adapters when applicable),
- expected result parity (status class, stable error code, and response envelope shape),
- expected state parity (same committed state and read-model projection),
- correlation and diagnostics expectations (event emitted with source + correlation id).

Execution expectations:

- Run parity cases in the native lane first for fast feedback.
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
- A9 runs A2/A5 parity checks first on the native lane, then confirms selected cases on device targets.
- A9 verifies A8 schema compatibility and correlation behavior in native CI prior to hardware smoke.
- A9 build scripts and CI templates standardize on the documented build-system entrypoints only.

## Backlog Breakdown

- A9.1 CI workflow segmentation (lint/build/unit/integration/conformance).
- A9.2 Interface parity runner and golden test cases.
- A9.3 Metadata schema golden snapshots.
- A9.4 Hardware smoke pipeline (`boot -> render -> show -> diagnostics`).
- A9.5 Release gate policy and failure triage template.
- A9.6 Native test target wiring + host-safe dependency shims.
- A9.7 Unity test utilities/fixtures and section-based suite organization.
- A9.8 Native parity/conformance CI gate before device smoke stage.
- A9.9 Build-command policy and CI template updates.

## Acceptance Criteria

- PR pipeline blocks merges on conformance violations.
- PR pipeline runs and passes the native test lane before merge.
- PR and release pipelines use the documented build system as the sole build/test orchestration entrypoint.
- Parity suite covers all core control operations.
- Release candidate requires green smoke results and schema compatibility checks.
- Build artifacts are reproducible across CI reruns under same revision.
