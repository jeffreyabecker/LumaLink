# Control Plane Removal Verification Plan

Purpose: define which tests and verification steps should survive the control-plane teardown and which old-runtime tests can be deleted.

This note satisfies `RESET-10` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Verification Principle

Tests should protect preserved business behavior and surviving architecture.

Tests should not survive merely to prove that deleted msgbus runtime scaffolding once existed.

## Tests That Are Strong Deletion Candidates

These tests primarily protect the old runtime, catalog, or serial scaffolding and are not protected artifacts for this removal backlog:

- `test/test_native/test_a2_message_bus.cpp`
- `test/test_native/test_a2_message_registry.cpp`
- `test/test_native/test_a2_json_message_dispatcher.cpp`
- `test/test_native/test_a2_catalog_message_phase_f.cpp`
- `test/test_native/test_a6_serial_stream_framer.cpp`
- `web/test/catalogApi.test.js`

Deletion rule:

- if a test exists only to prove msgbus registration behavior, control-catalog publication, serial framing, or dynamic catalog-proxy behavior, delete it when the corresponding runtime feature is removed.

## Tests That Need Case-By-Case Review

These tests mix business behavior with old msgbus transport assumptions and should be reviewed before deletion:

- `test/test_native/test_a2_system_message_phase_f.cpp`
- `test/test_native/test_a2_rendering_message_phase_f.cpp`
- `test/test_native/test_a2_preset_message_phase_f.cpp`

Review rule:

- preserve the business assertions,
- delete the msgbus-envelope and transport-binding assertions,
- move surviving behavior checks to replacement seams or higher-level integration coverage when available.

## Tests Likely To Survive In Some Form

These tests are tied to domain behavior or browser-side models rather than the old runtime itself:

- `test/test_native/test_a2_preset_value_store.cpp`
- `test/test_native/test_a3_output_factory.cpp`
- browser model and service tests that do not depend on `web/src/api/catalog.js`

Examples of browser tests that should be reviewed for survival based on successor API seams:

- `web/test/outputManagementService.test.js`
- `web/test/segmentsService.test.js`
- `web/test/paletteManagementService.test.js`
- `web/test/sceneManagementService.test.js`

Survival rule:

- keep tests that validate preserved domain behavior or page-level model behavior,
- rewrite them against explicit replacement contracts when those contracts exist,
- do not keep them coupled to the old catalog-proxy path.

## Required Verification During Teardown

- confirm the repo still documents preserved business rules in `docs/backlog/plan/control-plane-validation-requirements-capture.md`,
- confirm removed tests are old-runtime-specific rather than behavior-protecting,
- confirm no build target still requires serial-control sources,
- confirm no browser flow still depends on `web/src/api/catalog.js`,
- confirm no production HTTP path still depends on msgbus route generation or control-catalog publication.

## Acceptance Rule For Broken Old-Runtime Tests

- When teardown intentionally breaks tests that only preserve the removed runtime shape, delete those tests rather than repairing them.
- Do not patch obsolete tests forward just to make the old architecture look partially alive.

## Done Condition

This verification plan is satisfied when:

- the repo can distinguish deletable old-runtime tests from behavior-preserving tests,
- the surviving verification surface aligns with the removal exit gate,
- no protected test still forces the old runtime, control catalog, or serial framing to remain in place.