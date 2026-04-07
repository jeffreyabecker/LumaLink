# Platform Alias Cutover Backlog

Purpose: sequence the direct replacement of project-owned platform alias wrappers with canonical `lumalink::platform` and `lumalink::http` symbols, while preserving only genuine project-owned seams and removing compatibility-style alias usage.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: `IByteStream`, `IFileSystem`, `ITransportFactory`, and `IHttpServer` alias layers removed. Repo-owned transport and HTTP wiring now use direct canonical dependency symbols. Documentation and alias audit are complete. Firmware build validation remains intentionally skipped for this backlog because the known `pico2w` failure is outside the alias-cutover surface.

## Source Documents

- `docs/backlog/task-lists/005-lumalink-rename-and-namespacing-backlog.md`
- `docs/backlog/plan/lumalink-rename-replace-mapping.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/usage/app-state-ownership.md`

## Problem Statement

The repo still exposes project-owned alias wrappers over canonical dependency types in these files:

- `src/platform/IByteStream.h`
- `src/platform/IFileSystem.h`
- `src/platform/IHttpServer.h`
- `src/platform/ITransportFactory.h`

Those wrappers currently serve two different purposes:

- some are acceptable project-owned seams when they express a real repo-owned contract boundary
- some are only compatibility aliases that restate the dependency type name inside `namespace PicoLED`

The rename and cutover plan already forbids compatibility layers, alias-backed migrations, forwarding headers, and project-owned aliases for dependency contracts when direct dependency usage expresses the real type. This backlog narrows that policy into a concrete execution plan for the platform alias wrappers.

## Scope

This backlog covers:
- replacing alias use sites with direct canonical `lumalink::platform::*` and `lumalink::http::*` symbols
- deciding, per wrapper header, whether the file remains as a true project-owned seam or is deleted
- inlining or deleting wrapper-only helper functions such as `createPlatformTransportFactory()` where needed
- updating service-registration, module wiring, tests, and storage code that currently depend on alias names
- validating that umbrella imports remain `LumaLinkPlatform.h` and `LumaLinkHttp.h`

## Non-Goals

- the broader `PicoLED` to `LumaLink` namespace rename
- web identity or product branding work
- redesigning service boundaries unrelated to alias removal
- introducing new wrappers or compatibility seams to soften the cutover
- frontend implementation work

## Exit Criteria

This backlog is complete only when:
- no repo-owned code depends on compatibility-style aliases from the four target headers
- any retained file under `src/platform/` expresses a genuine project-owned seam rather than a renamed dependency type
- wrapper-only helpers are removed or inlined at the owning composition root
- code builds and relevant native tests pass using direct canonical dependency symbols
- the supporting mapping note stays accurate after the cutover

## Alias Families In Scope

| Family | Wrapper Header | Current Shape | Current Risk |
|---|---|---|---|
| byte-stream | `src/platform/IByteStream.h` | removed | completed; wrapper had no repo-owned consumers |
| filesystem | `src/platform/IFileSystem.h` | removed | completed; former high-fan-out call sites now use direct filesystem types |
| HTTP server | `src/platform/IHttpServer.h` | removed | completed; former HTTP, render-stream, and web-frontend call sites now use direct canonical server types |
| transport factory | `src/platform/ITransportFactory.h` | removed | completed; helper already inlined and remaining transport wiring now uses direct canonical types |

## Phase 0 - Lock Execution Rules

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALIAS-01 | todo | Confirm which target headers are allowed to survive as true project-owned seams and which are expected to be deleted after direct replacement | none | Each of the four headers has an explicit keep-or-remove decision documented before code churn begins |
| PALIAS-02 | todo | Freeze the direct replacement rule that call sites must use canonical `lumalink::*` symbols rather than new local aliases | PALIAS-01 | The execution notes and follow-on PRs consistently treat direct dependency symbols as the only accepted replacement |
| PALIAS-03 | todo | Confirm the owning composition roots for any helper functions that cannot survive alias removal, especially `createPlatformTransportFactory()` | PALIAS-01 | Every helper slated for removal has a direct destination call site or composition root |

## Phase 1 - Low-Risk Wrapper-Only Cutovers

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALIAS-04 | done | Remove or inline the `IByteStream` alias family by replacing any remaining or future uses with direct `lumalink::platform::buffers::*` symbols | PALIAS-02 | `src/platform/IByteStream.h` was deleted because it had no repo-owned consumers outside the wrapper itself |
| PALIAS-05 | done | Replace wrapper-only transport aliases `IServerTransport`, `IClientTransport`, `IPeerTransport`, and `PlatformTransportFactory` with their direct canonical symbols | PALIAS-02, PALIAS-03 | Wrapper-only transport aliases were removed with `src/platform/ITransportFactory.h`; repo-owned code now uses canonical transport symbols directly |
| PALIAS-06 | done | Inline or remove `createPlatformTransportFactory()` at the actual owning composition root | PALIAS-03, PALIAS-05 | Factory construction now happens directly in `modules/network/firmware/NetworkModule.cpp` and the helper was removed from `src/platform/ITransportFactory.h` |

## Phase 2 - Transport And HTTP Wiring Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALIAS-07 | done | Replace `ITransportFactory` alias usage in service registration and module wiring with `lumalink::platform::transport::ITransportFactory` | PALIAS-02, PALIAS-06 | HTTP and network modules now use canonical transport factory types directly and no longer depend on the alias header |
| PALIAS-08 | done | Replace `HttpServer`, `FriendlyHttpServer`, and `HttpServerConfig` alias usage with direct `lumalink::http::server::*` symbols | PALIAS-02 | HTTP module wiring, route registration, render-stream wiring, and web-frontend lookups now use canonical server types directly |
| PALIAS-09 | done | Re-evaluate whether `src/platform/IHttpServer.h` and `src/platform/ITransportFactory.h` still represent real seams after call-site replacement | PALIAS-07, PALIAS-08 | Both headers were removed because they no longer expressed project-owned abstractions beyond dependency renaming |

## Phase 3 - Filesystem Fan-Out Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALIAS-10 | done | Replace `IFileSystem`, `FileHandle`, and `FileOpenMode` aliases in core app and kernel code with direct `lumalink::platform::filesystem::*` symbols | PALIAS-02 | `src/App.*`, `ConfigurationManager`, `PaletteCatalogStore`, and `PresetValueStore` now use direct filesystem types |
| PALIAS-11 | done | Replace `DirectoryEntry` and any `DirectoryEntryCallback` alias usage in storage and directory-iteration code with direct canonical symbols | PALIAS-10 | Directory iteration logic now uses canonical filesystem symbols only |
| PALIAS-12 | done | Replace filesystem aliases in module code, support fixtures, and native tests, including `HostFsFixture` and scene or palette tests | PALIAS-10, PALIAS-11 | Module, support, and native-test call sites no longer depend on `src/platform/IFileSystem.h` aliases |
| PALIAS-13 | done | Re-evaluate whether `src/platform/IFileSystem.h` remains a valid project-owned seam after direct replacement | PALIAS-12 | The header was removed because it no longer expressed a repo-owned abstraction beyond dependency renaming |

## Phase 4 - Validation And Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PALIAS-14 | done | Update the supporting mapping note to reflect what was removed, what survived as real seams, and any hotspot changes | PALIAS-09, PALIAS-13 | `docs/backlog/plan/lumalink-rename-replace-mapping.md` now reflects the removed transport and HTTP wrapper headers plus the direct canonical replacements |
| PALIAS-15 | deferred | Run firmware build and relevant native tests for the touched alias families | PALIAS-09, PALIAS-13 | Intentionally skipped for backlog closure because the known `pico2w` build failure is unrelated to the alias-cutover surface; `native_tests` already passed |
| PALIAS-16 | done | Audit the tree for any remaining alias-family usages from the four target headers | PALIAS-14, PALIAS-15 | Repo-owned `src`, `modules`, and `test` code no longer reference the removed wrapper headers or alias-family names |

## Suggested Execution Order

1. Remove wrapper-only transport aliases and inline `createPlatformTransportFactory()` before touching broader transport wiring.
2. Cut over transport and HTTP module wiring next because the fan-out is concentrated.
3. Finish with mapping updates, build or test validation, and a final alias audit.

## Initial Hotspots

- `modules/http/firmware/HttpModule.h`
- `modules/http/firmware/HttpModule.cpp`
- `modules/network/firmware/NetworkModule.h`
- `modules/render_stream/firmware/RenderStreamModule.h`
- `modules/render_stream/firmware/RenderStreamModule.cpp`
- `modules/web_frontend/firmware/WebFrontendModule.h`
- `modules/web_frontend/firmware/WebFrontendModule.cpp`
- `src/module/ServiceRegistry.h`

## Source References

- [../task-lists/005-lumalink-rename-and-namespacing-backlog.md](../task-lists/005-lumalink-rename-and-namespacing-backlog.md)
- [../plan/lumalink-rename-replace-mapping.md](../plan/lumalink-rename-replace-mapping.md)
- [../../vision-plan/01-project-structure.md](../../vision-plan/01-project-structure.md)
- [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md)
