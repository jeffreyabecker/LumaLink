# LumaLink Native Build Acceleration Backlog

Purpose: reduce native inner-loop build time by stopping unnecessary recompilation of stable external code, cutting repeated header parsing, and narrowing the default build graph to the targets developers actually need during day-to-day work.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/09-build-system.md`
- `docs/vision-plan/03-module-system.md`
- `CMakeLists.txt`
- `CMakePresets.json`
- `test/README.md`

## Problem Statement

The current native build graph recompiles or reparses too much stable code during normal app and test work.

Observed issues in the current build:

- Root CMake pulls major dependencies into the superbuild through `FetchContent`, which keeps third-party source acquisition and compilation directly coupled to the repo-local native build graph.
- The HTTP dependency is built from fetched source files inside this repo's native build rather than consumed as a prebuilt imported package, so stable external `.cpp` files are still part of the local incremental compile surface.
- Header-heavy dependencies such as ArduinoJson, LumaLinkJson, platform headers, and HTTP headers are reparsed across a large number of native translation units because no native precompiled-header strategy exists today.
- The default native configure preset enables both app and test lanes, which makes the common developer path broader than necessary when a contributor is only iterating on one target.
- The native build produces multiple large common-target variants with overlapping include surfaces and compile definitions, which increases repeated compile work even when the underlying code is mostly unchanged.
- The build does not currently expose an opt-in compiler cache path such as `sccache` or `ccache` through the checked-in presets.

These costs are especially painful because the outside code in question changes far less often than repo-local runtime code. The current shape optimizes for bootstrap convenience, but not for steady-state inner-loop speed.

## Audit Summary

### Current dependency intake model

- Root `CMakeLists.txt` uses `FetchContent` for LumaWave, lumalink-platform, lumalink-json, the HTTP source repo, and Unity.
- The HTTP library is compiled locally from fetched source files into `lumalink_http` rather than consumed as an installed package.
- Native targets link against imported or locally-built dependency targets from the same superbuild.

### Current native target model

- The native app, native tests, and no-OpenAPI native tests each build through separate common object-library layers with overlapping compile surfaces.
- The root preset enables both native app and native tests by default.
- Generated module-registry artifacts are already target-specific and are not the main suspected compile-time cost.

### Likely cost centers

- Local compilation of stable third-party `.cpp` sources.
- Repeated parsing of stable dependency headers across app and test targets.
- Broad default target enablement in the checked-in native preset.
- Rebuilding near-identical native variants when only one lane is needed.

### Interface-only dependency implications

- Not every external dependency can be accelerated through package-first binary reuse alone.
- `LumaWave` is consumed as an interface-only target in its own CMake, so the main native cost is header parsing and template instantiation rather than rebuilding dependency-owned `.cpp` files.
- `lumalink-platform` is also consumed as an interface-only target, and its likely cost comes from broad umbrella-header and platform-header inclusion rather than from source compilation.
- Those interface-only dependencies still matter for native build speed, but they need a different strategy: precompiled headers, narrower include surfaces, and moving heavyweight includes out of public headers.

## Goals

- Make the default native inner loop pay for fewer targets and fewer source files.
- Stop treating stable external libraries as repo-local compile work whenever packaging or imported-target reuse is practical.
- Add a supported compiler-cache path for developers and CI where available.
- Add a native precompiled-header strategy that reduces repeated parse cost without obscuring ownership.
- Reduce the cost of interface-only dependencies by shrinking transitive include surfaces and avoiding heavyweight umbrella-header use where possible.
- Preserve the current CMake-first workflow and module-selection model while making it faster.
- Keep embedded firmware-lane and native CMake concerns separate rather than trying to solve both lanes with one blunt mechanism.

## Non-Goals

- Converting the whole codebase to named C++ modules.
- Redesigning the module system or changing module-selection authority away from root CMake.
- Replacing the native test framework or changing test semantics as part of the performance work.
- Reworking the embedded firmware lane in the same backlog unless a later phase needs a narrow compatibility adjustment.
- Chasing micro-optimizations in individual source files before the build graph is fixed.

## Key Design Constraints

- Root `CMakeLists.txt` remains the source of truth for native target composition and enabled-module lists.
- The embedded `pico2w` firmware lane remains outside root CMake compilation; native build acceleration work must not assume root CMake builds embedded firmware.
- Stable dependency consumption should prefer explicit imported targets or package discovery over ad hoc local source globs.
- Any precompiled-header strategy should be applied narrowly to the native common targets rather than becoming a repo-wide hidden dependency.
- Compiler caching must remain optional and degrade gracefully on machines that do not have the cache tool installed.
- The checked-in build should remain reproducible for fresh developers even if a prebuilt-dependency path is introduced; source fallback may still be needed.

## Recommended End State

The target shape is:

1. Native configure presets can build app-focused and test-focused workflows separately instead of always enabling both lanes.
2. Developers can opt into compiler caching through checked-in preset or toolchain support without editing local build files by hand.
3. Native common targets use a small, intentional precompiled-header surface for the stable headers that dominate parse cost.
4. The HTTP library and other suitable stable dependencies are consumed through installed or imported targets first, with source-build fallback only when necessary.
5. Stable third-party code is built and cached independently from routine repo-local app or test iteration whenever practical.
6. Interface-only dependencies such as `LumaWave` and `lumalink-platform` are treated as parse-cost problems, with narrower includes and measured PCH coverage instead of binary-packaging assumptions.
7. Build-timing measurement is captured before and after each phase so acceleration claims are based on observed numbers rather than intuition.

## Recommended Starting Assumptions

- The highest-return first steps are compiler caching, precompiled headers, and narrower default presets.
- The highest structural payoff is to stop compiling the HTTP dependency from fetched source inside the main repo build.
- ArduinoJson is header-only in practice here, so parse-cost reduction should target PCH rather than a prebuilt-binary strategy.
- `LumaWave` and `lumalink-platform` should be treated primarily as interface-only parse-cost work, not as the same class of problem as the locally built HTTP sources.
- Dependency packaging should prefer `find_package(...)` first with `FetchContent` fallback rather than dropping bootstrap convenience entirely.
- Build-shape changes should be measured independently so the team can keep the wins that matter and revert the ones that add complexity without enough payoff.

### NBA-03 Preferred Dependency Consumption Direction

Selected direction:

- Prefer installed or imported dependency targets first for stable third-party libraries.
- Retain source-build fallback only as a bootstrap path for machines that do not yet have the dependency package set installed.

Rationale:

- This keeps the common developer path fast without making first-time setup impossible.
- It separates dependency churn from repo-local churn.
- It aligns with the goal of treating stable external code as infrastructure rather than as part of the everyday compile surface.

---

## Phase 0 - Baseline Measurement And Cost Attribution

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-00 | todo | Capture baseline configure and incremental build timings for native app, native tests, and no-OpenAPI native tests on at least one Windows developer machine | none | A short note records cold and warm timing baselines plus the commands used to gather them |
| NBA-01 | todo | Identify which outside targets and header families dominate current native rebuild cost | NBA-00 | The backlog or a supporting note names the main third-party compile and parse hotspots rather than assuming them |
| NBA-02 | todo | Separate source-compilation cost from header-parse cost so binary-packaging work and PCH work can be prioritized correctly | NBA-01 | The team has an explicit ranking of source-built dependencies versus header-heavy dependencies |
| NBA-03 | done | Decide whether the preferred long-term direction is imported packages first with source fallback, or continued source consumption with better caching only | NBA-01 | Selected: use imported or installed targets first where practical, with source fallback kept as a bootstrap path |

---

## Phase 1 - Fast Native Inner-Loop Wins

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-10 | todo | Add optional compiler-cache support for native CMake presets using `sccache` on Windows and a compatible launcher path on non-Windows hosts where applicable | NBA-00 | Checked-in presets or included CMake logic support cache-tool opt-in without breaking machines that do not have the tool installed |
| NBA-11 | todo | Add a narrow precompiled-header set to the native common targets for stable high-churn headers such as ArduinoJson and core dependency wrappers | NBA-02 | Native common targets build with a documented PCH surface and measurable parse-time reduction |
| NBA-12 | todo | Split the default native configure flow into narrower app-focused and test-focused presets so the common path does not always enable both large lanes | NBA-00 | Developers can choose app-only or test-only configure presets without local file edits |
| NBA-13 | todo | Measure and compare the effect of compiler caching, PCH, and narrower presets independently before stacking more changes | NBA-10, NBA-11, NBA-12 | Timing notes show which fast-win changes materially improved the native inner loop |

---

## Phase 2 - External Dependency Isolation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-20 | todo | Replace the current raw-source HTTP-library build path with a package-first or imported-target-first consumption model | NBA-03 | Native builds use an installed or imported HTTP target when available, with explicit fallback behavior documented |
| NBA-21 | todo | Audit LumaWave, lumalink-platform, lumalink-json, and Unity consumption paths to determine which should also move to package-first native consumption and which are interface-only parse-cost concerns instead | NBA-20 | Each major dependency has a chosen intake strategy with rationale rather than one blanket approach |
| NBA-22 | todo | Introduce a clear bootstrap fallback path so first-time developers can still configure and build without manually packaging every dependency up front | NBA-20 | Fresh-machine setup still works, but steady-state local builds can reuse prebuilt dependencies |
| NBA-23 | todo | Ensure dependency binary reuse works across the normal native app and native test workflows without hidden one-off setup steps | NBA-21, NBA-22 | App and test workflows both consume the same packaged dependency strategy consistently |

---

## Phase 3 - Interface-Only Dependency Parse-Cost Reduction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-30 | todo | Audit current uses of `<LumaLinkPlatform.h>` and other broad platform umbrella includes to identify files that only need narrower platform seams | NBA-02 | The repo has a concrete list of headers and source files that can replace umbrella includes with narrower ones |
| NBA-31 | todo | Replace unnecessary umbrella-header usage for `lumalink-platform` with narrower includes or forward declarations where public headers only need interfaces or value types | NBA-30 | Public headers stop pulling in large platform and OS-specific include trees when a smaller seam is sufficient |
| NBA-32 | todo | Identify the heaviest `LumaWave` include seams used in public headers and distinguish unavoidable type-level dependencies from convenience includes | NBA-02 | A measured shortlist exists for the `LumaWave` headers most worth attacking for parse-cost reduction |
| NBA-33 | todo | Reduce avoidable `LumaWave` transitive includes in repo-owned public headers by preferring narrower headers and pushing heavyweight includes into `.cpp` files where possible | NBA-32 | Repo-owned headers include only the `LumaWave` seams they actually need for their public contract |
| NBA-34 | todo | Re-evaluate the native PCH candidate set after platform and LumaWave include-surface cleanup so PCH covers the remaining stable heavy hitters rather than masking avoidable header sprawl | NBA-11, NBA-31, NBA-33 | The final PCH surface is intentionally small and informed by the include-cleanup work |

---

## Phase 4 - Native Target Graph Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-40 | todo | Review the native common object-library layering to identify overlapping targets or compile-definition splits that cause avoidable duplicate work | NBA-13 | The backlog records which common-target differences are necessary and which are accidental cost |
| NBA-41 | todo | Reduce unnecessary duplication between native test variants where the compile surfaces are substantially identical | NBA-40 | Repeated native variants are limited to differences that are still justified by live workflows |
| NBA-42 | todo | Audit broad source globs and generated-target dependencies to confirm they are not forcing avoidable recompilation during ordinary source edits | NBA-40 | The team knows which generators or globs are acceptable and which should be narrowed |
| NBA-43 | todo | Evaluate whether optional unity-build aggregation or similar compile-graph techniques are worthwhile for specific native-only targets after cache, packaging, and include-surface work is in place | NBA-41 | A documented decision exists, with measured results if tried, instead of speculative discussion |

---

## Phase 5 - Documentation, Tooling, And Rollout

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NBA-50 | todo | Update build docs to explain the new native preset choices, compiler-cache opt-in path, dependency consumption strategy, and header-surface expectations for interface-only dependencies | NBA-13, NBA-23, NBA-34 | `docs/vision-plan/09-build-system.md` and related workflow docs reflect the faster native path and the new interface-only dependency guidance |
| NBA-51 | todo | Add a short developer workflow note for measuring native build speed before and after changes | NBA-13 | Contributors can reproduce the timing checks without reverse-engineering local commands |
| NBA-52 | todo | Validate that CI or automation paths continue to work when cache tools are absent and packaged dependencies are unavailable | NBA-22, NBA-50 | The faster build strategy remains reproducible and robust in clean environments |
| NBA-53 | todo | Reassess whether any remaining recompilation pain is dominated by code structure rather than build plumbing after the previous phases land | NBA-52 | The team has a post-rollout follow-up note describing what still hurts and whether another backlog is warranted |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-NBA-1 | todo | Should `sccache` be the documented primary cache tool, or should the repo provide a neutral launcher seam that supports multiple cache tools equally? | Windows-first workflows suggest `sccache`, but a neutral seam may age better |
| DEC-NBA-2 | todo | Which exact headers belong in the native PCH surface, and which should stay outside it to avoid accidental broad coupling? | Keep the PCH intentionally small and measured |
| DEC-NBA-3 | done | Should stable third-party libraries continue to be built from fetched source inside the main repo build, or should the repo prefer installed or imported targets first? | Selected: prefer installed or imported targets first, with source fallback retained for bootstrap |
| DEC-NBA-4 | todo | Should the no-OpenAPI native test variant remain a first-class checked-in target, or should it become an opt-in troubleshooting lane after target-graph cleanup? | Its compile cost should be justified by a live workflow, not historical inertia |
| DEC-NBA-5 | todo | Which `lumalink-platform` seams should remain available through the umbrella include for convenience, and which repo-owned call sites should be required to use narrower headers directly? | The answer should balance ergonomics against transitive include cost |
| DEC-NBA-6 | todo | Which `LumaWave` include hot spots are worth explicit wrapper or forward-declaration work, and which are truly fundamental to the repo's public type contracts? | Only measured hot spots should justify deeper interface cleanup |

## Source References

- `CMakeLists.txt`
- `CMakePresets.json`
- `docs/vision-plan/09-build-system.md`
- `compile_commands.json`
- `.out/build/windows-msvc-debug/.ninja_log`
