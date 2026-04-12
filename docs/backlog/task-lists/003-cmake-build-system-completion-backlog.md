# CMake Build System Completion Backlog

Purpose: finish the post-migration build-system work now that CMake owns target module selection, module declarations live under `modules/*/Module.cmake`, and generator tooling consumes CMake-selected manifests. This backlog focuses on removing remaining ambiguity, duplicate metadata authority, stale docs, and ad hoc build seams.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current State

The major migration work is already in place:

- Root `CMakeLists.txt` owns enabled-module lists for `native_app`, `native_tests`, and `pico2w`.
- Module declarations are registered through `modules/*/Module.cmake` and aggregated by `cmake/ModuleMetadata.cmake`.
- CMake emits a per-target selected-module manifest under `out/build/<preset>/generated/<target>/module/`.
- `tools/gen_module_list.py` and `tools/gen_web_module_aliases.py` now consume the CMake-generated selection manifest rather than using `modules.json` as the target-selection input.
- Native runtime entrypoint and host runtime sources are no longer compiled from `src/main_native.cpp` and `src/platform/native/*`; they are explicitly owned under `modules/native_runtime/`.

The remaining work is now a completion and consolidation problem rather than a greenfield migration problem.

## Observed Gaps

- Module metadata authority is still split across `Module.cmake`, `module.json`, and `modules.json`.
- Root CMake enabled-module lists duplicate target compatibility information that still exists in `modules.json`.
- Generator scripts and module docs still contain stale `modules.json`-first language even though selection now comes from the CMake manifest.
- The web build still hardcodes the Windows preset in `web/package.json` and writes generated alias metadata into the source tree.
- There is no checked-in schema or explicit contract doc for the CMake-generated module-selection manifest.
- Some repo guidance still describes the project as CMake-first globally even though the embedded firmware lane is not yet fully CMake-built.
- `modules/native_runtime/` participates in native builds outside the standard module declaration path and needs an explicit long-term policy.

## Goals

- Define one clear source-of-truth split between build selection, module catalog metadata, and firmware/web registration metadata.
- Remove stale assumptions that `modules.json` still decides the active module set.
- Make the web build consume generated module metadata through a target-aware, cross-platform workflow.
- Add enough validation and contract testing that build-profile drift is caught automatically.
- Clarify the role of CMake versus PlatformIO for native and embedded targets.

## Non-Goals

- Reverting the current CMake module selection model.
- Adding runtime dynamic module loading.
- Replacing all Python generator tooling unless a clear build-owned replacement is warranted.
- Converting the embedded firmware build to CMake in this backlog unless explicitly approved later.

## Design Intent

The desired end state is:

1. Root CMake remains the authority for the selected module set per build profile.
2. Module-local `Module.cmake` declarations remain the authority for build-facing source/include/web participation metadata.
3. `module.json` remains only if it still carries runtime or generator metadata that is not better expressed in CMake; otherwise its role is reduced or removed deliberately.
4. `modules.json` either becomes generated catalog output or is narrowed to a clearly documented non-selection role.
5. Web tooling consumes generated target-aware artifacts without platform-specific script assumptions.

---

## Phase 0 - Baseline Audit

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-00 | todo | Capture the current post-migration build topology: enabled-module lists, declaration flow, generated manifests, registry generation path, and web alias generation path | none | A current-state note exists and reflects the live CMake/module pipeline rather than the old JSON-first design |
| BLD-01 | todo | Inventory all stale references that still describe `modules.json` as the active module-selection authority | BLD-00 | A repo-wide callsite list exists for docs, scripts, and tests that need wording or behavior updates |
| BLD-02 | done | Document current unresolved ownership questions: `modules.json`, `module.json`, `Module.cmake`, and `modules/native_runtime/` | BLD-00 | Open design decisions are explicit before cleanup begins |

---

## Phase 1 - Metadata Authority Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-10 | done | Decide the long-term role of `modules.json`: generated catalog output, compatibility manifest, or removable legacy artifact | BLD-02 | The repo has one documented answer for why `modules.json` still exists |
| BLD-11 | done | Decide the long-term role of `module.json` versus `Module.cmake`, including which metadata must stay data-driven and which should move into build declarations | BLD-02 | The build and generator metadata split is documented and defensible |
| BLD-12 | done | Remove duplicated target-selection authority by choosing whether compatibility lives only in root CMake profile lists or is validated against retained JSON metadata | BLD-10, BLD-11 | There is no silent duplication of selection logic without parity enforcement |
| BLD-13 | done | Add automated parity validation for any metadata intentionally duplicated across `Module.cmake`, `module.json`, and retained catalog files | BLD-12 | Configure or test failures catch drift immediately |

### Phase 1 Resolution Notes

- `modules.json` remains checked in as the module catalog and external-tool compatibility manifest; it is not the active build-selection authority.
- Root CMake profile lists remain the sole authority for the selected module set per target.
- `Module.cmake` owns build-facing metadata such as source roots, include roots, web directory participation, and configure-time target compatibility.
- `module.json` owns module identity, user-facing metadata, dependency metadata used by registry generation, and firmware registration metadata.
- Where `Module.cmake`, `module.json`, and `modules.json` intentionally duplicate facts, configure-time parity validation must keep them in sync.

---

## Phase 2 - Generated Manifest Contracts

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-20 | todo | Define and check in a schema or equivalent contract document for the CMake-generated selected-module manifest | BLD-00 | Generated manifest structure is versioned and formally documented |
| BLD-21 | todo | Add tool-level tests that validate manifest parsing, dependency ordering expectations, and generator consumption behavior | BLD-20 | Manifest consumers fail under test when the contract breaks |
| BLD-22 | todo | Decide whether the selected-module manifest should remain an internal build artifact or become a first-class public build contract | BLD-20 | Manifest visibility and compatibility expectations are documented |

---

## Phase 3 - Web Build Integration Completion

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-30 | todo | Replace hardcoded `windows-msvc-debug` assumptions in `web/package.json` with a target-aware, cross-platform configure/build invocation strategy | BLD-00 | Web dev/build scripts work without a Windows-only preset assumption |
| BLD-31 | todo | Decide whether `web/build-generated/module-aliases.generated.json` should continue to be emitted into the source tree or staged from the build output directory | BLD-30 | Generated alias artifact location is intentional and documented |
| BLD-32 | todo | Ensure web alias generation is driven by the same active target/profile selection used by native builds and local frontend workflows | BLD-31 | `pico2w` and `native_app` frontend workflows resolve module aliases from the correct selected-module manifest |
| BLD-33 | todo | Update or add tests around web alias generation so they no longer encode stale `modules.json` setup assumptions | BLD-32 | Tool tests describe the current manifest-driven flow only |

---

## Phase 4 - CMake Profile and Target Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-40 | todo | Clarify the meaning of `pico2w` in the CMake module profile lists given that embedded compilation is not currently performed by root CMake | BLD-02 | The repo documents whether `pico2w` is a metadata-only selection profile or part of a future build path |
| BLD-41 | todo | Decide whether enabled-module lists should stay inline in `CMakeLists.txt`, move to dedicated profile files, or move into presets/cache variables | BLD-40 | Build-profile ownership is explicit and maintainable |
| BLD-42 | todo | Define the long-term build policy for `modules/native_runtime/`: ordinary declared module, special native-only build unit, or documented exception | BLD-02 | Native runtime ownership matches the documented module/build model |
| BLD-43 | todo | Add configure-time diagnostics or generated reports that show the final selected module set, ordered dependency graph, and selected sources/include dirs per target | BLD-41 | Build output makes profile resolution inspectable without reading CMake internals |

---

## Phase 5 - Build Documentation Update

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-50 | todo | Update the primary build-system documentation to describe the live CMake module-selection flow, generated selection manifests, and generator handoff points | BLD-10, BLD-11, BLD-20 | The main build docs describe the current selection and generation pipeline accurately end-to-end |
| BLD-51 | todo | Document the current division of responsibility between CMake, Python generators, Vite, and any remaining PlatformIO-owned embedded workflows | BLD-50 | Contributors can tell which tool owns native builds, embedded builds, generated manifests, and web alias generation |
| BLD-52 | todo | Add explicit guidance for build profiles and targets, including what `native_app`, `native_tests`, and `pico2w` mean today and which of them are metadata-only versus executable build lanes | BLD-40, BLD-50 | Build docs no longer leave profile meaning implicit or contradictory |
| BLD-53 | todo | Update build-oriented examples and command snippets so they reflect the current preset-driven and target-aware workflow | BLD-50, BLD-51, BLD-52 | High-signal build docs contain runnable examples that match the live repo workflow |

---

## Phase 6 - Documentation and Onboarding Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-60 | todo | Update `modules/README.md` so new module authoring reflects `Module.cmake` registration and current generator flow | BLD-11 | Module onboarding instructions no longer tell contributors to wire selection through obsolete steps |
| BLD-61 | todo | Update module-system docs to describe the actual CMake-selected manifest flow and the remaining role of JSON metadata | BLD-10, BLD-11 | `docs/vision-plan/03-module-system.md` is internally consistent with the live build |
| BLD-62 | todo | Update web integration docs to stop describing `modules.json` as the active web-module selector | BLD-31 | Web architecture docs match the manifest-driven alias generation flow |
| BLD-63 | todo | Sweep generator docstrings, comments, and examples so they describe current inputs and contracts accurately | BLD-20, BLD-33 | No high-signal build tooling entrypoint still claims to be modules.json-first when it is not |

---

## Phase 7 - Completion Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BLD-70 | todo | Verify native configure, build, and test presets succeed with the cleaned-up module metadata flow | BLD-13, BLD-43, BLD-63 | `windows-msvc-debug` native configure/build/test path stays green |
| BLD-71 | todo | Verify frontend dev and build workflows succeed for both `pico2w` and `native_app` target contexts using the updated alias-generation flow | BLD-32, BLD-62 | Frontend module alias selection is correct in both major target modes |
| BLD-72 | todo | Verify the repo no longer has contradictory documentation or onboarding steps about module selection authority | BLD-53, BLD-60, BLD-61, BLD-62, BLD-63 | A repo-wide search finds no major contradictory build-selection guidance |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-1 | done | `modules.json` remains checked in as authoritative catalog and compatibility metadata, but not as the active build-selection authority | This preserves external-tool compatibility while keeping target selection in CMake |
| DEC-2 | done | `Module.cmake` owns build-facing metadata; `module.json` owns identity, registry, and user-facing metadata | Configure-time parity validation now guards the duplicated facts that remain intentionally mirrored |
| DEC-3 | todo | Should web-generated artifacts live under the source tree or the active build directory? | Affects frontend scripts and developer ergonomics |
| DEC-4 | todo | Is `pico2w` in CMake a real build profile, a metadata profile, or both in stages? | Needed for honest documentation |
| DEC-5 | todo | Should `modules/native_runtime/` join the declaration model or stay an explicit special case? | Needed to keep the model coherent |

## Source References

- `CMakeLists.txt`
- `CMakePresets.json`
- `cmake/ModuleMetadata.cmake`
- `modules/*/Module.cmake`
- `modules.json`
- `modules/*/module.json`
- `modules/README.md`
- `tools/module_config.py`
- `tools/gen_module_list.py`
- `tools/gen_web_module_aliases.py`
- `tools/tests/test_web_build_contracts.py`
- `web/package.json`
- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/web-ui-module-integration-architecture.md`