# LumaLink Rename And Namespacing Backlog

Purpose: sequence the product rename from PicoLED to LumaLink while establishing one coherent naming strategy across C++ namespaces, build macros, public strings, browser metadata, native storage paths, package names, and documentation.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: not started.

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
- the macro and build-flag prefix (`PICOLED_*`)
- file and header names such as `PicoLedBuild.h` and `PicoLedConfig.h`
- the default device or hostname slug (`picoled`) and native host storage directories
- browser metadata prefixes such as `picoled:*`
- web package names, dev tooling labels, and local-dev host targets

That coupling makes a simple rename risky. An opportunistic string replacement would likely leave the repo in a mixed state where brand, code namespace, public contracts, and compatibility shims drift apart.

The current namespace tree is also only partially systematic. Some namespaces align well to ownership boundaries, while others reflect helper-local or historical naming such as `PicoLED::Detail`, `PicoLED::RenderingJson::Detail`, and other mixed-depth patterns that are not clearly tied to directory ownership.

This backlog exists to make the rename deliberate rather than cosmetic.

## Scope

This backlog covers:

- selecting `LumaLink` as the canonical user-facing product name
- defining the canonical root C++ namespace and the migration path from `PicoLED`
- defining a folder-aligned subnamespace strategy for firmware, modules, platform code, render code, and tests
- renaming build/config identifiers, compile-time macro prefixes, and header names where appropriate
- renaming browser titles, package names, schema titles, metadata prefixes, and local-dev targets where appropriate
- defining storage and hostname migration rules for native host paths and device-facing defaults
- documenting which old names remain as temporary compatibility shims and how long they are allowed to survive

## Non-Goals

- redesigning module boundaries or ownership just because names are changing
- changing the LumaWave dependency naming or exposing LumaWave internals differently
- rewriting route structure, persisted document shapes, or CQRS contracts unless a rename forces an explicit compatibility decision
- doing a broad file-layout refactor unrelated to naming coherence
- renaming every internal helper namespace in isolation without a documented target strategy

## Naming Strategy Goals

- Separate brand identity, code identity, and compatibility identity instead of assuming one spelling must drive every surface forever.
- Prefer one canonical root namespace and a small set of predictable child namespaces that map to owned domains or directories.
- Keep compatibility shims explicit, time-boxed, and documented rather than allowing dual naming to become permanent.
- Avoid partial rename states where browser, firmware, docs, and native tooling each present a different product identity.
- Preserve build and runtime stability while the rename is in flight.

## Observed Rename-Sensitive Surfaces

- Root and nested C++ namespaces across `src/`, `modules/`, and `test/`
- Compile-time macro prefixes and project constants in `src/PicoLedBuild.h` and `src/PicoLedConfig.h`
- Public-facing strings such as project name, device name, browser titles, and schema titles
- Native host storage and temp-directory paths under `PicoLED` and `picoled`
- Web metadata keys under the `picoled:` prefix
- Web package naming and dev server identifiers such as `picoled-ui` and `picoled.local`
- Module template defaults that still generate `PicoLED` namespace metadata

## Phase 1 - Naming Policy Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-01 | todo | Lock the canonical naming matrix for brand, root namespace, macro prefix, device slug, metadata prefix, and package prefix | none | One documented table states the target spelling for each naming surface and makes explicit where compatibility names are temporarily allowed |
| NAME-02 | todo | Decide whether the canonical root code namespace becomes `LumaLink` directly or whether a staged alias-backed migration is required | NAME-01 | The repo has a clear stance for source code: direct rename, alias bridge, or another documented migration shape |
| NAME-03 | todo | Define the target subnamespace strategy by ownership boundary and directory mapping | NAME-01 | The docs describe expected namespace shapes such as root, render, platform, native, arduino, test, and module-owned subnamespaces without ad hoc drift |
| NAME-04 | todo | Define the compatibility policy for existing public names such as `PICOLED_*`, `picoled.local`, browser metadata prefixes, and generated schema titles | NAME-01 | Every externally visible rename-sensitive surface is classified as immediate rename, staged compatibility shim, or intentionally retained legacy spelling |

## Phase 2 - Inventory And Migration Design

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-05 | todo | Produce a concrete inventory of rename-sensitive source, docs, tooling, web, and runtime surfaces | NAME-01, NAME-03 | The backlog or a companion note lists the main rename surfaces with enough detail to execute the work in batches rather than by blind search-and-replace |
| NAME-06 | todo | Define the rollout order so build macros, source namespaces, browser metadata, and storage paths do not break simultaneously | NAME-05 | The migration sequence is documented with a safe order of operations and explicit rollback boundaries |
| NAME-07 | todo | Define compatibility shims for code and build surfaces | NAME-02, NAME-04, NAME-06 | The plan states whether old headers, namespace aliases, macro forwarding defines, or transitional constants will exist and when they must be removed |
| NAME-08 | todo | Define storage and hostname migration rules for native app data roots, service paths, and device identity defaults | NAME-04, NAME-06 | The rename plan covers how existing native data directories and device-facing defaults move from `PicoLED` or `picoled` to `LumaLink` or `lumalink` without silent data loss |

## Phase 3 - Core Firmware And Test Namespace Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-09 | todo | Rename or alias the root C++ namespace according to the policy from Phase 1 | NAME-02, NAME-07 | Core firmware code builds cleanly against the chosen canonical root namespace and any temporary alias surface is narrow and documented |
| NAME-10 | todo | Normalize folder-owned child namespaces and reduce ad hoc helper namespace drift | NAME-03, NAME-09 | Namespace shapes across `src/`, `modules/`, and `test/` follow one documented ownership model rather than a mix of historical local patterns |
| NAME-11 | todo | Migrate test and support code to the canonical namespace family | NAME-09, NAME-10 | Test fixtures, helpers, and suites compile against the new namespace strategy without inventing a separate parallel naming model |
| NAME-12 | todo | Rename or bridge core build and config headers and constants such as `PicoLedBuild.h`, `PicoLedConfig.h`, and `PICOLED_*` | NAME-01, NAME-07, NAME-09 | The build surface reflects the chosen naming strategy and any compatibility bridge is centralized rather than scattered across call sites |

## Phase 4 - Public Identity, Web, And Tooling Surfaces

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-13 | todo | Update canonical project and device identity strings to `LumaLink` and the chosen slug forms | NAME-01, NAME-08, NAME-12 | The runtime defaults, browser identity, and docs no longer present `PicoLED` as the primary product name |
| NAME-14 | todo | Rename or explicitly retain web metadata prefixes and frontend package identifiers | NAME-01, NAME-04, NAME-06 | The repo has a consistent policy for `picoled:*`, `picoled-ui`, Vite plugin labels, and related frontend naming surfaces |
| NAME-15 | todo | Update local-dev host targets, URLs, and native runtime path labels to the chosen `LumaLink` branding rules | NAME-08, NAME-13, NAME-14 | Local development targets, service defaults, and native runtime paths follow one naming policy with documented compatibility behavior where needed |
| NAME-16 | todo | Update generators, templates, and schema metadata so newly generated code does not reintroduce `PicoLED` | NAME-12, NAME-14, NAME-15 | Module templates, generated metadata, and schema titles emit the canonical new names by default |

## Phase 5 - Documentation, Validation, And Shim Removal

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAME-17 | todo | Update vision, usage, and backlog docs to describe the new naming strategy and any deliberate legacy exceptions | NAME-03, NAME-13, NAME-16 | Docs consistently present `LumaLink` as the product identity and explain any remaining legacy names that still exist temporarily |
| NAME-18 | todo | Add or update validation covering firmware builds, native tests, web build, and rename-sensitive path behavior | NAME-11, NAME-12, NAME-15, NAME-16 | The renamed repo passes the relevant build and test flows and proves that storage-path or compatibility behavior works as designed |
| NAME-19 | todo | Remove transitional compatibility shims once downstream code and tooling are fully migrated | NAME-17, NAME-18 | Temporary alias namespaces, compatibility headers, and forwarding macros are deleted on purpose rather than lingering indefinitely |

## Sequencing Notes

- Do not start with a blind global replace. Lock the naming matrix first.
- Decide the compatibility policy for macros, metadata prefixes, and storage paths before renaming those surfaces in code.
- Prefer making generation and template outputs correct before removing shims, otherwise new code will keep reintroducing the old name.
- Keep the root namespace and build-macro migration coordinated so headers, preprocessor guards, and code references do not diverge.
- Treat native storage-path migration as a data-compatibility change, not just a branding change.

## Source References

- [../task-lists/007-iot-connectivity-and-provisioning-backlog.md](../task-lists/007-iot-connectivity-and-provisioning-backlog.md)
- [../../vision-plan/00-overview.md](../../vision-plan/00-overview.md)
- [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md)
- [../../vision-plan/07-web-and-http.md](../../vision-plan/07-web-and-http.md)
- [../../usage/web-ui-module-integration-architecture.md](../../usage/web-ui-module-integration-architecture.md)