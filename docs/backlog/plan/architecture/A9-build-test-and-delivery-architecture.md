# A9 — Build, Test, and Delivery Architecture

## Objective

Ensure architecture correctness is continuously verified through reproducible builds, conformance tests, and release gating.

## Scope

- Firmware/web build reproducibility.
- Architecture conformance checks.
- Cross-interface parity tests.
- Release smoke and regression workflows.

## Required Capabilities

1. Deterministic build outputs for firmware and web artifacts.
2. Automated checks for core architecture invariants.
3. Interface parity test suite for REST/Serial/DDP.
4. Golden-schema verification for metadata contracts.
5. Release pipeline smoke test on representative hardware profile.

## Conformance Invariants

- Adapters do not mutate state outside command handlers.
- Queries are side-effect free.
- Render mutable state owned by render task.
- Effect descriptor metadata includes required compatibility fields.
- Output descriptors validate before runtime swap.

## Example Test Harness Contracts

```cpp
struct ParityCase
{
    std::string name;
    std::function<CommandResult(ControlSource)> invoke;
    std::function<bool()> verifyState;
};

class InterfaceParityRunner
{
public:
    bool run(const ParityCase& testCase)
    {
        auto http = testCase.invoke(ControlSource::Http);
        auto serial = testCase.invoke(ControlSource::Serial);
        auto ddp = testCase.invoke(ControlSource::Ddp);

        return http.ok == serial.ok
            && serial.ok == ddp.ok
            && testCase.verifyState();
    }
};
```

## Integration Contracts

- A9 validates contracts produced by A2/A3/A4/A5/A7/A8.
- A9 consumes health and diagnostics schemas from A8 for CI assertions.
- A9 reports release readiness back to roadmap milestones.

## Backlog Breakdown

- A9.1 CI workflow segmentation (lint/build/unit/integration/conformance).
- A9.2 Interface parity runner and golden test cases.
- A9.3 Metadata schema golden snapshots.
- A9.4 Hardware smoke pipeline (`boot -> render -> show -> diagnostics`).
- A9.5 Release gate policy and failure triage template.

## Acceptance Criteria

- PR pipeline blocks merges on conformance violations.
- Parity suite covers all core control operations.
- Release candidate requires green smoke results and schema compatibility checks.
- Build artifacts are reproducible across CI reruns under same revision.
