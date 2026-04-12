# CMake Module Metadata Hybrid Backlog

Purpose: migrate module build selection to a CMake-aware model while preserving generated JSON outputs for web tooling and keeping one consistent module-selection truth across native app, native tests, and firmware targets.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Background

Current behavior has a selection mismatch:
- Module registry generation is target-aware (`tools/module_config.py` + `tools/gen_module_list.py`),
- Native CMake source collection is currently broad enough to compile module firmware sources that should be excluded for a given target,
- Web alias metadata is generated from module JSON tooling.

The target design is a hybrid model:
- CMake becomes build-authoritative for module source/include selection,
- modules declare build metadata near their own source (module-local CMake declaration),
- root CMake keeps a top-level enabled-module list per target profile,
- CMake generates JSON outputs needed by Vite and related web tooling,
- transition keeps existing JSON-based tooling alive until parity is verified.

## Goals

- Eliminate drift between compiled modules and registered modules.
- Make native test builds module-aware so target-incompatible firmware code is not compiled.
- Keep module metadata close to module ownership boundaries.
- Preserve generated JSON artifacts for web tooling.
- Support profile-specific module selections (for example `pico2w`, `native_app`, `native_tests`) without duplicating logic across scripts.

## Non-Goals

- Full runtime dynamic module loading.
- Immediate removal of all JSON-based tooling in the first migration phase.
- Frontend implementation changes beyond consuming generated module metadata.

## Design Summary

1. Introduce a module declaration API in CMake (for example `lumalink_declare_module(...)`).
2. Move source/include/target compatibility metadata into each module directory through module-local CMake files.
3. Keep an explicit root-level enabled-module list for each build profile.
4. Aggregate selected module metadata in root CMake and generate:
   - Module registry input/output for firmware registration,
   - Vite/web JSON metadata outputs,
   - optional diagnostics snapshots for CI comparison.
5. Run a transition period where JSON tooling and CMake-generated metadata can be compared for parity.

---

## Phase 0 - Baseline and Guardrails

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-00 | todo | Capture current module selection behavior for `native_tests`, `native_app`, and `pico2w` including known mismatch cases | none | A documented baseline exists with concrete include/compile examples per target |
| CMOD-01 | todo | Define migration guardrails: no runtime behavior changes, module order parity, and generated artifact parity expectations | CMOD-00 | Guardrails are documented and accepted for the migration |
| CMOD-02 | todo | Add a CI-visible comparison artifact showing selected modules and compiled module sources for each target | CMOD-01 | Build output includes per-target module selection snapshots usable for parity checks |

---

## Phase 1 - CMake Module Declaration API

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-10 | done | Add a root CMake helper API (for example `lumalink_declare_module`) to register module metadata (name, deps, targets, firmware header/class, sources, include dirs, optional web metadata) | CMOD-01 | Helper API exists and supports all metadata needed by current module/build tooling |
| CMOD-11 | done | Add root CMake aggregation storage for declared modules and deterministic dependency-safe ordering | CMOD-10 | CMake can produce an ordered selected-module list from declarations and enabled profile list |
| CMOD-12 | done | Validate declaration failures (missing module dependency, duplicate module name, invalid target compatibility) with actionable configure-time errors | CMOD-11 | Invalid declarations fail at configure time with explicit diagnostics |

---

## Phase 2 - Module-Local CMake Declarations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-20 | done | Add module-local CMake declaration files for each existing module under `modules/*` and register through root CMake | CMOD-12 | Every in-tree module declares metadata via CMake with no source-glob fallback required |
| CMOD-21 | done | Wire root CMake enabled-module lists by target profile (`native_tests`, `native_app`, `pico2w`) | CMOD-20 | Root CMake can configure each target using an explicit enabled-module list |
| CMOD-22 | done | Replace broad module source globs with selected module declaration outputs for source and include lists | CMOD-21 | Target build compiles only selected module sources/includes for the active profile |

---

## Phase 3 - Generated JSON Outputs for Web Tooling

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-30 | done | Generate module metadata JSON from CMake aggregation for web tooling consumption (module aliases/navigation inputs as required) | CMOD-11 | CMake emits deterministic JSON equivalent to current required web inputs |
| CMOD-31 | done | Integrate generated JSON path into web build flow so Vite consumes CMake-generated metadata | CMOD-30 | Web build uses generated JSON metadata without manual JSON edits |
| CMOD-32 | done | Preserve schema compatibility (or publish an explicit schema/version bump) for generated JSON consumers | CMOD-30 | JSON consumers validate and run with no contract ambiguity |

---

## Phase 4 - Registry and Build Selection Parity

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-40 | done | Ensure module registry generation uses the same selected-module set CMake compiles (single selection authority path) | CMOD-22 | Compiled modules and registered modules match exactly per target |
| CMOD-41 | done | Add parity checks that compare old JSON/script selection vs new CMake selection during transition | CMOD-40 | Parity report is green for all supported targets |
| CMOD-42 | done | Document and resolve any intentional deviations (if needed) with explicit migration notes | CMOD-41 | All selection deltas are either fixed or explicitly accepted and documented |

---

## Phase 5 - Transition and Decommissioning

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-50 | done | Switch native CMake targets to CMake-owned module metadata path by default | CMOD-42 | `lumalink_native_app` and `lumalink_native_tests` both build from declaration-driven module selection |
| CMOD-51 | done | Keep JSON tooling as compatibility fallback for one stabilization window with warning output when used | CMOD-50 | Fallback remains available but clearly marked deprecated |
| CMOD-52 | done | Remove deprecated duplicate selection paths once parity and stability goals are met | CMOD-51 | Only one authoritative module-selection path remains |

---

## Phase 6 - Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMOD-60 | done | Verify target-aware native tests compile only selected compatible modules and exclude incompatible firmware portions | CMOD-50 | Native test target no longer fails from target-incompatible module compilation |
| CMOD-61 | done | Verify web build receives equivalent module metadata via generated JSON outputs | CMOD-31 | Vite/web build metadata is correct under all supported target profiles |
| CMOD-62 | done | Validate dependency-order stability for module registration and startup across targets | CMOD-40 | Startup order remains dependency-safe and deterministic |

---

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-1 | done | Root enabled-module lists currently live as top-level CMake variables keyed by target profile | This keeps the first migration cut explicit and easy to inspect in IDE configure output; later work can move them into profile files or generated inputs if needed |
| DEC-2 | done | Module-local declarations currently live in `modules/*/Module.cmake` includes | This keeps room for future per-module build logic without conflating metadata declaration with independent build targets |
| DEC-3 | done | Keep `modules.json` as module catalog metadata for external tooling compatibility; keep the selected-module manifest as the target-selection contract | Avoid silent consumer breakage while preserving a single build-selection authority |

## Current Migration Notes

- The CMake declaration path now covers the in-tree selectable modules that already publish `module.json` metadata.
- Module declarations now support root-based source and include discovery so module-owned source additions do not require hand-edited per-file CMake lists.
- Native runtime support sources remain outside the selectable module declaration path; they are wired explicitly because they are platform runtime seams rather than catalog modules.
- Native CMake targets no longer rely on the broad `modules/*/firmware/*.cpp` glob.
- Native validation is green for `cmake --build --preset windows-msvc-debug --target lumalink_native_tests` using the declaration-driven source selection path.
- Root CMake now emits per-profile selected-module manifests and native builds feed those manifests into module registry generation.
- Web alias generation now consumes the CMake-selected manifest through profile-specific CMake targets, while preserving the existing alias JSON contract for Vite.
- The legacy `modules.json` target-selection fallback has been removed from registry and web alias generation; the CMake-selected manifest is now the only supported module-selection input for those generators.
- Transition parity was verified during the migration slice and the temporary duplicate-selection comparison path has now been removed.
- Phase 6 validation is complete: `lumalink_native_tests` builds cleanly from the selected native-test manifest, and that manifest excludes `web_frontend`, `palette_management`, and `scene_management` while retaining the native-test-compatible firmware modules.
- Phase 6 web verification is complete: profile-specific alias outputs generated from the `native_app` and `pico2w` manifests preserve the expected Vite alias contract and expose the same module-owned web roots for enabled frontend modules.
- Phase 6 startup-order verification is complete: generated registries keep dependency-safe order (`network` before `http`, `http` before `effects_core`/`presets`, `web_frontend` before its dependents), `ModuleManager` preserves generated order at runtime, and the native app reaches `state":"Running"` with HTTP bootstrap readiness logged during startup.

## Source References

- `CMakeLists.txt`
- `modules.json`
- `tools/module_config.py`
- `tools/gen_module_list.py`
- `tools/gen_web_module_aliases.py`
- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/09-build-system.md`
- `docs/backlog/plan/architecture/A9-build-test-and-delivery-architecture.md`
- `docs/backlog/plan/architecture/A12-cast-target-device-profile.md`
