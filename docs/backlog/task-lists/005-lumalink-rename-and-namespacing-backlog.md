# LumaLink Rename And Namespacing Backlog

Purpose: sequence the product rename from PicoLED to LumaLink while establishing one coherent naming strategy across C++ namespaces, build macros, public strings, browser metadata, native storage paths, package names, dependency names, and documentation.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phases 1 through 5 are complete. Core firmware, generated registry, build/config headers, source-of-truth docs, and validation surfaces now use the canonical `lumalink` / `LumaLink*` names directly, and the final audit has not found surviving repo-owned compatibility wrappers on the active cutover paths.

## Source Documents

- `docs/vision-plan/00-overview.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/app-state-ownership.md`

## Problem Statement

The repo currently uses `PicoLED` in several different roles at once:

- the user-facing product name in docs, page titles, schema titles, and config defaults
- the root C++ namespace and test/support namespace family
- the macro and build-flag prefix (`LUMALINK_*`)
- file and header names such as `PicoLedBuild.h` and `PicoLedConfig.h`
- the default device or hostname slug (`picoled`) and native host storage directories
- browser metadata prefixes such as `picoled:*`
- web package names, dev tooling labels, and local-dev host targets

That coupling makes a simple rename risky. An opportunistic string replacement would likely leave the repo in a mixed state where brand, code namespace, public contracts, and dependency names drift apart.

The current namespace tree is also only partially systematic. Some namespaces align well to ownership boundaries, while others reflect helper-local or historical naming such as `PicoLED::Detail`, `PicoLED::RenderingJson::Detail`, and other mixed-depth patterns that are not clearly tied to directory ownership.

This backlog exists to make the rename deliberate rather than cosmetic.

This backlog also treats the dependency rename and extraction as a hard cutover. The HTTP server dependency is being renamed to `lumalink::http` and the platform layer is moving to the separate `lumalink::platform` library at `C:\ode\lumalink-platform`. PicoLED must cut over directly to those canonical names and packages. Do not keep compatibility layers, namespace aliases, forwarding headers, macro bridges, dual include roots, or staged shims for this rename.

Dependency import rule: use `LumaLinkHttp.h` for HTTP-library imports and `LumaLinkPlatform.h` for platform-library imports. Do not use dependency-internal include paths or specific internal headers from those libraries inside PicoLED.

Test filesystem rule: any filesystem-dependent tests, fixtures, or support helpers must use `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h`. Do not keep old test-only wrappers, aliases, or direct dependency-internal memory-filesystem includes.

## Scope

This backlog covers:

- selecting `LumaLink` as the canonical user-facing product name
- defining the canonical root C++ namespace and the direct cutover from `PicoLED`
- defining a folder-aligned subnamespace strategy for firmware, modules, platform code, render code, and tests
- renaming build/config identifiers, compile-time macro prefixes, and header names where appropriate
- renaming browser titles, package names, schema titles, metadata prefixes, and local-dev targets where appropriate
- defining storage and hostname migration rules for native host paths and device-facing defaults
- updating dependencies, include roots, and build references from the current HTTP/platform packages to `lumalink::http` and `lumalink::platform`
- standardizing dependency imports on `LumaLinkHttp.h` and `LumaLinkPlatform.h` rather than dependency-internal header paths
- moving filesystem-dependent tests and support fixtures to `lumalink::platform::memory::MemoryFileSystem`
- removing project-owned aliases to LumaWave symbols and using direct `lw::*` symbols where those dependency types are the real contract
- removing old names outright rather than preserving temporary compatibility shims, aliases, or bridges

## Non-Goals

- redesigning module boundaries or ownership just because names are changing
- changing the LumaWave dependency naming itself
- rewriting route structure, persisted document shapes, or CQRS contracts unless a rename forces an explicit compatibility decision
- doing a broad file-layout refactor unrelated to naming coherence
- renaming every internal helper namespace in isolation without a documented target strategy
- preserving backward-compatible rename bridges such as alias namespaces, forwarding headers, compatibility macros, or dual dependency wiring

## Naming Strategy Goals

- Separate brand identity and code identity where useful without inventing a permanent compatibility identity.
- Prefer one canonical root namespace and a small set of predictable child namespaces that map to owned domains or directories.
- Use one canonical name per surface and remove old spellings instead of keeping compatibility shims, aliases, or bridges.
- Avoid partial rename states where browser, firmware, docs, and native tooling each present a different product identity.
- Avoid partial rename states where browser, firmware, docs, native tooling, and external dependencies each present a different product identity.
- Preserve build and runtime stability while the rename is in flight.
- Cut over dependency namespaces, package references, and include roots directly to `lumalink::http` and `lumalink::platform` without dual wiring.

## Observed Rename-Sensitive Surfaces

- Root and nested C++ namespaces across `src/`, `modules/`, and `test/`
- Compile-time macro prefixes and project constants in `src/PicoLedBuild.h` and `src/PicoLedConfig.h`
- Public-facing strings such as project name, device name, browser titles, and schema titles
- Native host storage and temp-directory paths under `PicoLED` and `picoled`
- Web metadata keys under the `picoled:` prefix
- Web package naming and dev server identifiers such as `picoled-ui` and `picoled.local`
- Module template defaults that still generate `PicoLED` namespace metadata
- Build dependencies and package references that still point at the current HTTP server library instead of `lumalink::http`
- Platform abstractions, transport interfaces, filesystem interfaces, and factory includes that now belong in `lumalink::platform`
- Direct includes of dependency-internal headers that should be replaced by `LumaLinkHttp.h` or `LumaLinkPlatform.h`
- Filesystem-dependent tests and support fixtures that still use pre-cutover in-memory filesystem types instead of `lumalink::platform::memory::MemoryFileSystem`
- Project-owned aliases to LumaWave symbols such as `lw::Color` that should be removed in favor of direct `lw::*` usage
- Compatibility-oriented wrapper seams or alias headers that would delay a direct dependency cutover

## Phase 1 - Naming Policy Lock

Phase exit gate: do not leave this phase until the naming policy explicitly forbids compatibility layers, aliases, shims, forwarding headers, dual include roots, and dependency-internal include usage.

Phase 1 documentation outcome:

- The canonical naming matrix is now recorded in `docs/backlog/plan/lumalink-rename-replace-mapping.md`.
- The no-shim and umbrella-header-only dependency policy is documented in the backlog and vision docs.
- The target directory-to-namespace strategy is documented in `docs/vision-plan/02-coding-guidelines.md`.
- Rename-sensitive public and dependency-facing surfaces are classified for direct replacement in the supporting mapping note.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-01 | done | Lock the canonical naming matrix for brand, root namespace, macro prefix, device slug, metadata prefix, package prefix, dependency package names, and dependency namespaces | none | One documented table states the target spelling for each naming surface and names `LumaLink`, `lumalink::http`, and `lumalink::platform` as the canonical cutover targets with no compatibility spellings retained |
| NAME-02 | done | Lock the hard-cutover policy for the root code namespace and dependency namespaces with no alias-backed migration | NAME-01 | The repo has a clear no-shim stance for source and dependencies: direct rename only, with no alias namespace, compatibility bridge, forwarding header, dual include root, or dependency-internal include usage |
| NAME-03 | done | Define the target subnamespace strategy by ownership boundary and directory mapping | NAME-01 | The docs describe expected namespace shapes such as root, render, platform, native, arduino, test, and module-owned subnamespaces without ad hoc drift |
| NAME-04 | done | Classify existing public names and dependency surfaces for direct replacement with no retained legacy spellings | NAME-01 | Every externally visible rename-sensitive surface, including `LUMALINK_*`, `picoled.local`, metadata prefixes, package names, dependency references, and dependency import surfaces, is classified as immediate rename with no compatibility layer, alias, shim, or library-internal include path |

## Phase 2 - Inventory And Migration Design

Phase exit gate: do not leave this phase until the migration design shows a direct cutover path for every rename-sensitive surface and explicitly rejects any compatibility layer, alias, shim, wrapper seam, forwarding header, or internal dependency include path.

Phase 2 documentation outcome:

- The supporting mapping note now contains the concrete rename inventory, explicit file and namespace mappings, and the rollout order.
- The dependency cutover plan now names the canonical package identities, import surfaces, namespace replacements, and compatibility-seam removal rules.
- Native storage and hostname migration rules now specify canonical roots, migration ownership, and the no-fallback policy for old branded paths and hostnames.
- `docs/usage/app-state-ownership.md` now records that `NativeRuntimeHost` owns native default-root migration rather than individual managers.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-05 | done | Produce a concrete inventory of rename-sensitive source, docs, tooling, web, runtime, and dependency surfaces | NAME-01, NAME-03 | The backlog or the supporting mapping note at `docs/backlog/plan/lumalink-rename-replace-mapping.md` lists the main rename and dependency-cutover surfaces, including `lumalink::http`, `lumalink::platform`, `LumaLinkHttp.h`, and `LumaLinkPlatform.h` references, with enough detail to execute the work in batches rather than by blind search-and-replace |
| NAME-06 | done | Define the rollout order so dependency updates, build macros, source namespaces, browser metadata, and storage paths cut over cleanly in one direction | NAME-05 | The migration sequence is documented with a safe order of operations that performs direct replacements without compatibility layers, dual wiring, or rollback-only shims left in the tree |
| NAME-07 | done | Define the dependency cutover from the current HTTP/platform packages to `lumalink::http` and `lumalink::platform` | NAME-02, NAME-04, NAME-06 | The plan names every dependency, include-root, namespace, build-reference, and umbrella-header change required for direct adoption of `lumalink::http` and `lumalink::platform`, requires `LumaLinkHttp.h` and `LumaLinkPlatform.h` as the import surfaces, and explicitly forbids alias wrappers, compatibility headers, and internal library includes |
| NAME-08 | done | Define storage and hostname migration rules for native app data roots, service paths, and device identity defaults | NAME-04, NAME-06 | The rename plan covers how existing native data directories and device-facing defaults move from `PicoLED` or `picoled` to `LumaLink` or `lumalink` without silent data loss and without retaining legacy fallback names |

## Phase 3 - Core Firmware And Test Namespace Cleanup

Phase exit gate: do not leave this phase until code and tests compile against the canonical namespaces and dependency umbrellas only, filesystem-dependent tests use `lumalink::platform::memory::MemoryFileSystem`, project-owned aliases to LumaWave symbols are removed in favor of direct `lw::*` usage, and no compatibility layers, aliases, shims, wrapper seams, forwarding headers, or direct internal dependency includes remain.

Phase 3 implementation outcome:

- completed: project-owned alias wrappers for `IByteStream`, `IFileSystem`, `ITransportFactory`, and `IHttpServer` were removed in favor of direct canonical dependency usage
- completed: repo-owned filesystem, transport, and HTTP wiring now use `LumaLinkPlatform.h`, `LumaLinkHttp.h`, and direct `lumalink::*` symbols rather than wrapper alias headers
- completed: filesystem-dependent native tests use `lumalink::platform::memory::MemoryFileSystem` through the shared host fixture rather than separate legacy test filesystem wiring
- completed: core entrypoints, app composition, generated module registry, and module metadata now use canonical `lumalink` namespaces and `LumaLinkBuild.h` / `LumaLinkConfig.h` include surfaces
- completed: repo-owned LumaWave alias cleanup tracked by this phase no longer appears in the active source surfaces audited for the cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-09 | done | Rename the root C++ namespace directly to the canonical target from Phase 1 | NAME-02, NAME-07 | Core firmware code builds cleanly against the chosen canonical root namespace with no temporary alias namespace, bridge header, or shimmed symbol surface |
| NAME-10 | done | Normalize folder-owned child namespaces, remove project-owned LumaWave symbol aliases, and reduce ad hoc helper namespace drift | NAME-03, NAME-09 | Namespace shapes across `src/`, `modules/`, and `test/` follow one documented ownership model rather than a mix of historical local patterns, project-owned aliases to LumaWave symbols are removed in favor of direct `lw::*` usage, and no legacy namespace aliases remain |
| NAME-11 | done | Migrate test and support code to the canonical namespace family and move fs-dependent test fixtures to `lumalink::platform::memory::MemoryFileSystem` | NAME-09, NAME-10 | Test fixtures, helpers, and suites compile against the new namespace strategy, filesystem-dependent tests use `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h`, and no separate parallel naming model or compatibility alias remains |
| NAME-12 | done | Rename core build and config headers, constants, dependency includes, and references such as `PicoLedBuild.h`, `PicoLedConfig.h`, `LUMALINK_*`, `lumalink::http`, `lumalink::platform`, and project-owned LumaWave symbol aliases | NAME-01, NAME-07, NAME-09 | Dependency umbrella imports, build/config header renames, root-namespace cutover, and repo-owned alias cleanup are landed on the active source surfaces tracked by this phase |

## Phase 4 - Public Identity, Web, And Tooling Surfaces

Phase exit gate: do not leave this phase until all public, tooling, and generation surfaces use the canonical names directly and no compatibility labels, fallback names, legacy prefixes, or dependency wrapper seams remain.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-13 | done | Update canonical project and device identity strings to `LumaLink` and the chosen slug forms | NAME-01, NAME-08, NAME-12 | The runtime defaults, browser identity, and docs no longer present `PicoLED` as the primary product name |
| NAME-14 | done | Rename web metadata prefixes and frontend package identifiers to the canonical names with no retained legacy prefixes | NAME-01, NAME-04, NAME-06 | The repo uses one consistent policy for metadata keys, package identifiers, Vite labels, and related frontend naming surfaces, with no `picoled:*` or similar legacy compatibility spelling kept around |
| NAME-15 | done | Update local-dev host targets, URLs, and native runtime path labels to the chosen `LumaLink` branding rules | NAME-08, NAME-13, NAME-14 | Local development targets, service defaults, and native runtime paths follow one naming policy with no legacy hostnames, fallback labels, or compatibility path aliases left behind |
| NAME-16 | done | Update generators, templates, schema metadata, and generated dependency imports so newly generated code does not reintroduce `PicoLED` or internal dependency include paths | NAME-12, NAME-14, NAME-15 | Module templates, generated metadata, schema titles, and generated dependency imports emit the canonical new names by default and use `LumaLinkHttp.h` and `LumaLinkPlatform.h` instead of dependency-internal headers |

## Phase 5 - Documentation And Validation

Phase exit gate: do not leave this phase until documentation and validation prove the hard cutover is complete and the tree contains no compatibility layer, alias, shim, forwarding header, wrapper seam, dual dependency reference, or internal dependency include path.

Phase 5 implementation outcome:

- completed: source-of-truth vision, usage, and backlog docs now describe `LumaLink`, `lumalink::http`, and `lumalink::platform` as the canonical identities and preserve the no-shim hard-cutover policy
- completed: validation now covers `pio run -e pico2w`, `pio test -e native_tests`, the module-gated web build path, direct HTTP clock wiring, and the logger timestamp migration away from the deleted time shim
- completed: final active-tree audit confirmed canonical web metadata prefixes, cache keys, native path slugs, generated titles, test defaults, and dependency umbrella imports on the repo-owned source surfaces tracked by this backlog

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-17 | done | Update vision, usage, and backlog docs to describe the new naming strategy and the hard dependency cutover with no legacy exceptions | NAME-03, NAME-13, NAME-16 | Docs consistently present `LumaLink`, `lumalink::http`, and `lumalink::platform` as the canonical identities and explicitly state that compatibility layers, aliases, shims, and forwarding bridges are not allowed |
| NAME-18 | done | Add or update validation covering firmware builds, native tests, web build, dependency wiring, import-surface enforcement, filesystem-test cutover, and rename-sensitive path behavior | NAME-11, NAME-12, NAME-15, NAME-16 | The renamed repo passes the relevant build and test flows and proves that dependency wiring, namespace usage, include roots, umbrella-header usage, `lumalink::platform::memory::MemoryFileSystem` test usage, and path behavior all work after the hard cutover without compatibility scaffolding |
| NAME-19 | done | Audit the tree to confirm no compatibility layers, aliases, shims, forwarding headers, dual dependency references, internal dependency includes, or old test filesystem types survived the cutover | NAME-17, NAME-18 | A final audit confirms the tree contains no temporary alias namespaces, compatibility headers, macro forwarding defines, wrapper seams, old dependency references, direct dependency-internal include paths, or pre-cutover filesystem test types |

## Sequencing Notes

- Do not start with a blind global replace. Lock the naming matrix first.
- Do not plan for compatibility layers, aliases, shims, forwarding headers, or macro bridges at any stage. This backlog assumes a hard cutover.
- Cut the dependency surfaces over directly to `lumalink::http` and `lumalink::platform`; do not keep dual package references, alias namespaces, or wrapper seams.
- Use `LumaLinkHttp.h` for HTTP-library imports and `LumaLinkPlatform.h` for platform-library imports. Do not include dependency-internal headers from either library.
- Cut filesystem-dependent tests and fixtures over directly to `lumalink::platform::memory::MemoryFileSystem`; do not keep old test wrappers or alias filesystem types.
- Remove project-owned aliases to LumaWave symbols as part of the direct cutover; use direct `lw::*` symbols where LumaWave types are the actual dependency contract.
- Decide the direct replacement policy for macros, metadata prefixes, storage paths, and dependency references before renaming those surfaces in code.
- Prefer making generation and template outputs correct before broad source renames so new code does not reintroduce the old name.
- Keep the root namespace and build-macro migration coordinated so headers, preprocessor guards, and code references do not diverge.
- Keep dependency renames coordinated with namespace, include-root, and build-file edits so the tree never settles into a mixed old/new naming state.
- Treat native storage-path migration as a data-compatibility change, not just a branding change.

## Source References

- [../task-lists/007-iot-connectivity-and-provisioning-backlog.md](../task-lists/007-iot-connectivity-and-provisioning-backlog.md)
- [../plan/lumalink-rename-replace-mapping.md](../plan/lumalink-rename-replace-mapping.md)
- [../../vision-plan/00-overview.md](../../vision-plan/00-overview.md)
- [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md)
- [../../vision-plan/07-web-and-http.md](../../vision-plan/07-web-and-http.md)
- [../../usage/web-ui-module-integration-architecture.md](../../usage/web-ui-module-integration-architecture.md)