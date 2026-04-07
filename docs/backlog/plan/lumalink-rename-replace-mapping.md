# LumaLink Rename Replace Mapping

Purpose: track the concrete rename and replace work required to cut the repo over from PicoLED and the old HTTP or platform dependency layout to the canonical `LumaLink`, `lumalink::http`, and `lumalink::platform` names.

This is a supporting document for [../task-lists/005-lumalink-rename-and-namespacing-backlog.md](../task-lists/005-lumalink-rename-and-namespacing-backlog.md). It is not a backlog itself. Use it as the working inventory and progress tracker for rename-sensitive surfaces.

Hard-cutover rules:

- Do not keep compatibility layers, aliases, forwarding headers, bridge macros, or shim namespaces.
- Use `LumaLinkHttp.h` for HTTP-library imports.
- Use `LumaLinkPlatform.h` for platform-library imports.
- Do not include dependency-internal headers from either library.
- Filesystem-dependent tests, fixtures, and support helpers must use `lumalink::platform::memory::MemoryFileSystem`.
- Do not keep project-owned aliases for LumaWave symbols when direct `lw::*` usage expresses the real contract.

Status legend:

- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on prerequisite work outside this repo
- `n/a`: not applicable after later design decisions

## Canonical Naming Matrix

This table locks the Phase 1 naming policy for externally visible and high-fan-out rename surfaces.

| Surface | Canonical Target | Notes |
|---|---|---|
| User-facing product name | `LumaLink` | Use for docs, page titles, API titles, and user-facing labels. |
| Root C++ namespace | `LumaLink` | Replace `PicoLED` directly; do not keep alias namespaces. |
| Build and config header family | `LumaLink*.h` | `src/PicoLedBuild.h` and `src/PicoLedConfig.h` are expected to move to `LumaLink` header names. |
| Compile-time macro prefix | `LUMALINK_` | Replace `LUMALINK_*` directly when code migration starts. |
| Device slug | `lumalink` | Use for default device identifiers and slug-shaped runtime strings unless a narrower domain-specific suffix is required. |
| Local-dev host | `lumalink.local` | Direct replacement for `picoled.local`; no fallback hostname policy. |
| Browser metadata prefix | `lumalink:` | Direct replacement for `picoled:` metadata keys and related storage key prefixes. |
| Browser cache key prefix | `lumalink:` | Keep aligned with metadata prefix rather than inventing a second browser identity. |
| Frontend package prefix | `lumalink-` | Direct replacement for `picoled-` package or tooling identifiers such as `picoled-ui`. |
| HTTP dependency package identity | `lumalink::http` | Direct cutover target for the renamed HTTP dependency. |
| Platform dependency package identity | `lumalink::platform` | Direct cutover target for extracted platform abstractions. |
| HTTP import surface | `LumaLinkHttp.h` | Do not include dependency-internal HTTP headers in repo-owned files. |
| Platform import surface | `LumaLinkPlatform.h` | Do not include dependency-internal platform headers in repo-owned files. |
| LumaWave symbol usage | direct `lw::*` symbols | Remove project-owned aliases such as `lw::Color` instead of renaming them to a new project alias family. |

## Canonical Namespace Strategy

This section locks the directory-to-namespace policy for the rename. Use these as the target shapes when source renames begin.

| Ownership Or Directory | Target Namespace Shape | Notes |
|---|---|---|
| repo-wide shared runtime under `src/` | `LumaLink` | Default root namespace for project-owned runtime code. |
| project-owned platform seams under `src/platform/` | `LumaLink` plus domain-local types, or `LumaLink::Platform` only when a project-owned namespace is genuinely needed | Do not mirror `lumalink::platform` names just to wrap them. |
| Arduino-specific adapters under `src/platform/arduino/` | `LumaLink::Arduino` | For project-owned Arduino adapter types and bootstrap code. |
| Native-specific adapters under `src/platform/native/` | `LumaLink::Native` | For host-native adapters and bootstrap code. |
| render-owned code and render-specific helpers | `LumaLink::Render` | Preferred replacement for current render-oriented nested namespaces. |
| test support and native test helpers under `test/support/` | `LumaLink::Test` | Single test/support namespace family. |
| module-owned firmware under `modules/<module>/firmware/` | `LumaLink::<ModuleDomain>` | Example: `LumaLink::Fire`, `LumaLink::Network`. Keep module metadata aligned with this. |
| helper-local implementation details | `<OwningNamespace>::Detail` | Allowed only as an implementation detail under an owning namespace, not as an orphan top-level taxonomy. |

## Public Surface Replacement Policy

Phase 1 classification for public and dependency-facing rename surfaces:

| Surface Class | Replacement Policy | Notes |
|---|---|---|
| product strings and titles | immediate direct replacement | Do not keep `PicoLED` as a secondary display label. |
| root and nested project namespaces | immediate direct replacement | No alias namespaces or transitional `using` bridges. |
| build macros and env-var names | immediate direct replacement | Do not add forwarding defines from `LUMALINK_*` to `LUMALINK_*`. |
| header file names | immediate direct replacement | Do not keep forwarding headers with old names. |
| metadata prefixes, cache keys, and package identifiers | immediate direct replacement | Do not keep dual prefixes or fallback parsing rules. |
| dependency package names and namespaces | immediate direct replacement | Use `lumalink::http` and `lumalink::platform` only. |
| dependency include roots | immediate direct replacement | Use `LumaLinkHttp.h` and `LumaLinkPlatform.h` only. |
| filesystem-dependent test seams | immediate direct replacement | Use `lumalink::platform::memory::MemoryFileSystem` only. |
| project-owned aliases to LumaWave symbols | immediate direct replacement | Use direct `lw::*` symbols instead of keeping local aliases for dependency types. |

## Rollout Order

Phase 2 rollout policy for the hard cutover:

1. Finish the documentation lock first: naming matrix, namespace strategy, dependency cutover rules, and storage-path migration rules.
2. Update generators, templates, and schema defaults so new generated output stops emitting `PicoLED`, `picoled`, `picoled:`, and dependency-internal include paths.
3. Cut build wiring to the canonical dependency set in one pass: add or keep `lumalink::platform`, replace old HTTP package references with `lumalink::http`, and remove dual package references.
4. Replace dependency import surfaces in repo-owned code with `LumaLinkHttp.h` and `LumaLinkPlatform.h`, then remove `src/platform/HttpServerAdvancedCompat.h` instead of evolving it.
5. Move filesystem-dependent tests and support code to `lumalink::platform::memory::MemoryFileSystem` before broad namespace churn so test fixtures are already on the canonical platform seam.
6. Remove project-owned aliases to LumaWave symbols once dependency imports are already stable, so render and output code move directly to `lw::*` types before broad namespace cleanup finishes.
7. Rename high-fan-out build headers, macros, root namespace surfaces, and module metadata once dependency imports and direct LumaWave symbol usage are already stable.
8. Sweep public identity surfaces together: titles, package names, metadata keys, cache keys, hostnames, user-agent strings, and generated API titles.
9. Apply native runtime storage migration in the bootstrap root so canonical `LumaLink` paths are populated before broader validation.
10. Audit for zero shims, zero alias namespaces, zero project-owned LumaWave symbol aliases, zero forwarding headers, zero internal dependency includes, and zero old storage or hostname fallbacks.

## Dependency Cutover Plan

This section is the direct Phase 2 design for `NAME-07`.

| Surface | Current State | Canonical Target | Migration Rule |
|---|---|---|---|
| HTTP dependency package | old `pico-httpserveradvanced` package identity and references | `lumalink::http` | Replace package references directly; do not keep alias package names, wrapper packages, or dual `lib_deps` entries beyond the short-lived edit window of the cutover branch. |
| Platform dependency package | extracted `lumalink-platform` workspace dependency | `lumalink::platform` | Keep the separate platform dependency and treat it as the only home for platform contracts previously bundled with the HTTP library. |
| HTTP import surface | old compat header or internal includes | `LumaLinkHttp.h` | All repo-owned code imports HTTP types through `LumaLinkHttp.h` only. |
| Platform import surface | old compat header or internal includes | `LumaLinkPlatform.h` | All repo-owned code imports platform types through `LumaLinkPlatform.h` only. |
| Old compatibility seam | `src/platform/HttpServerAdvancedCompat.h` | removed | Replace call sites directly, then delete the seam. Do not rename it into a second compatibility layer. |
| Dependency namespaces | `HttpServerAdvanced::*`, `httpadv::v1::*` | `lumalink::http::*` and `lumalink::platform::*` | Replace by actual owner namespace at each call site; do not keep `using` aliases or wrapper typedefs. |
| Filesystem test seam | `httpadv::v1::platform::memory::MemoryFileSystem` | `lumalink::platform::memory::MemoryFileSystem` | Replace tests and support fixtures directly through `LumaLinkPlatform.h`. |
| LumaWave symbol aliases | project-owned aliases such as `lw::Color` | direct `lw::*` symbol usage | Replace local aliases directly instead of renaming them to a new project-owned alias family. |

Cutover rules:

- Do not leave repo-owned files on dependency-internal include paths after the branch lands.
- Do not keep both old and new package references in committed build files.
- Do not keep a project-owned namespace tree that mirrors dependency names just to soften the rename.
- The only accepted project-owned seams are actual domain abstractions such as `IFileSystem` or `ITransportFactory`, updated to depend on canonical dependency types.

## Native Storage And Hostname Migration Rules

This section is the direct Phase 2 design for `NAME-08`.

### Hostname Rules

- Canonical network and local-dev hostname: `lumalink.local`.
- Replace `picoled.local` directly in Vite proxy targets, docs, examples, and mDNS expectations.
- Do not keep automatic fallback probing across both hostnames in committed code.
- If transition-period operator guidance is needed, document it externally as upgrade instructions rather than baking fallback hostnames into the product.

### Native Runtime Path Rules

- Canonical native runtime vendor or product directory name: `LumaLink` for title-case OS-managed app-data roots and `lumalink` for lowercase Linux-style share roots.
- Canonical runtime working leaf remains `.app_runtime_data`.
- Replace the existing roots under `PicoLED` or `picoled` directly:
	- Windows service: `C:/ProgramData/PicoLED/.app_runtime_data` -> `C:/ProgramData/LumaLink/.app_runtime_data`
	- Windows user: `%LOCALAPPDATA%/PicoLED/.app_runtime_data` or `%APPDATA%/PicoLED/.app_runtime_data` -> `%LOCALAPPDATA%/LumaLink/.app_runtime_data` or `%APPDATA%/LumaLink/.app_runtime_data`
	- macOS service: `/Library/Application Support/PicoLED/.app_runtime_data` -> `/Library/Application Support/LumaLink/.app_runtime_data`
	- macOS user: `~/Library/Application Support/PicoLED/.app_runtime_data` -> `~/Library/Application Support/LumaLink/.app_runtime_data`
	- Linux service: `/var/lib/picoled/.app_runtime_data` -> `/var/lib/lumalink/.app_runtime_data`
	- Linux user: `${XDG_DATA_HOME}/picoled/.app_runtime_data` or `~/.local/share/picoled/.app_runtime_data` -> `${XDG_DATA_HOME}/lumalink/.app_runtime_data` or `~/.local/share/lumalink/.app_runtime_data`
	- temp bootstrap fallback: `picoled-native-app` -> `lumalink-native-app`

### Migration Ownership Rules

- `NativeRuntimeHost` is the authoritative owner of resolved native runtime roots and any rename-time migration from old default paths to canonical new default paths.
- `ConfigurationManager`, `SceneManager`, `PaletteCatalogStore`, and other managers continue to own their persisted documents within the chosen root; they do not decide the root path policy.
- If the user passes an explicit CLI data-root override, that explicit path is authoritative and should not be silently rewritten by branding rules.
- For auto-resolved default paths only, bootstrap may perform a one-time migration from the old default root to the new canonical root before the app opens manager-owned files.

### Migration Execution Rules

- Prefer a one-time move of the old default root into the new canonical root when the new root does not yet exist.
- If a safe move is not possible, fail clearly or require an explicit operator action; do not settle into long-term dual-root reads.
- After a successful migration, only the canonical `LumaLink` or `lumalink` root is used.
- Do not read from the old root as a permanent fallback after bootstrap completes.
- Treat migration as a bootstrap concern and log it as an explicit lifecycle event so support and tests can observe the decision.

## Detailed File Mappings

Use this section as the concrete file rename or replace worksheet. The `To` column is the intended canonical target. Where the exact destination file name still needs a final naming decision, keep the entry and resolve it before implementation.

| From | To | Status | Notes |
|---|---|---|---|
| `src/PicoLedBuild.h` | `src/LumaLinkBuild.h` | todo | High-fan-out header rename. Must move all direct includes at the same time. |
| `src/PicoLedConfig.h` | `src/LumaLinkConfig.h` | todo | Identity and default-device settings live here. |
| `src/platform/HttpServerAdvancedCompat.h` | remove; replace includes with `LumaLinkHttp.h` or `LumaLinkPlatform.h` at call sites | todo | This file must not survive as a forwarding or bridge layer. |
| `src/platform/IHttpServer.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::http` types | todo | File may stay if it remains a project-owned seam, but it must stop depending on the old compat header. |
| `src/platform/ITransportFactory.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::platform` types | todo | Same seam rule as `IHttpServer.h`. |
| `src/platform/IByteStream.h` | removed; use canonical `lumalink::platform::buffers::*` symbols directly if future byte-stream call sites appear | done | Removed because the wrapper had no repo-owned consumers outside the header itself. |
| `src/platform/IFileSystem.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::platform` types | todo | Project-owned seam is acceptable; compatibility alias behavior is not. |
| `test/support/include/HostFsFixture.h` | same file, but replace in-memory filesystem type with `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h` | todo | First required filesystem-test cutover site. |
| `tools/gen_module_list.py` generated `namespace PicoLED` text | generated `namespace LumaLink` text in `src/module/ModuleRegistry.h` | todo | Generator output change, not just hand edit of generated file. |
| `modules/*/module.json` namespace fields | canonical `LumaLink` namespace family in each module manifest | todo | Update every module manifest together with schema/template updates. |
| `docs/schemas/module.template.json` namespace default | canonical `LumaLink` namespace default | todo | Prevents newly generated modules from reintroducing old names. |
| `web/package.json` package name `picoled-ui` | canonical package name, likely `lumalink-ui` | todo | Keep `package-lock.json` in sync. |
| `web/package-lock.json` package name `picoled-ui` | canonical package name, likely `lumalink-ui` | todo | Lockfile must match package manifest. |
| `web/index.html` title `PicoLED` | `LumaLink` | todo | Static top-level web title. |
| `modules/web_frontend/web/index.html` title and `picoled:*` meta tags | canonical title and metadata prefix | todo | Includes `nav-root`, `current-page`, and nav label metadata. |
| `web/vite.config.ts` proxy target `picoled.local` | canonical host target, likely `lumalink.local` | todo | Also review env-var names in the same file. |
| `tools/ResolveNativeBuildLocks.ps1` namespace `PicoLed.NativeBuildLocks` | canonical PowerShell namespace under `LumaLink` | todo | Mixed-case special case. |
| `web/build-generated/http-openapi.json` title `PicoLED HTTP API` | canonical generated API title | todo | Generated artifact; fix generator or source contract, not just the artifact. |

## Detailed Include Mappings

These are direct include-level replacements required by the hard cutover.

| From | To | Status | Notes |
|---|---|---|---|
| `#include "platform/HttpServerAdvancedCompat.h"` | `#include "LumaLinkHttp.h"` and or `#include "LumaLinkPlatform.h"` as needed | todo | Split by actual type ownership; do not recreate a project forwarding header. |
| `#include <HttpServerAdvanced.h>` | `#include "LumaLinkHttp.h"` | todo | Must disappear from PicoLED-owned files. |
| `#include <httpadv/v1/platform/TransportFactory.h>` | `#include "LumaLinkPlatform.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/staticfiles/StaticFilesBuilder.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketCallbacks.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketContext.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketUpgradeHandler.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| any direct dependency-internal memory filesystem header include | `#include "LumaLinkPlatform.h"` | todo | Applies to tests and support fixtures. |

## Detailed Namespace Mappings

Use these mappings when renaming code symbols, module metadata, and generated source.

### Root Namespace Family

| From | To | Status | Notes |
|---|---|---|---|
| `PicoLED` | `LumaLink` | todo | Root namespace for all project-owned C++ code. |
| `PicoLED::Detail` | `LumaLink::Detail` or owning-domain replacement after policy lock | todo | Prefer folder-owned namespaces where possible. |
| `PicoLED::Render` | `LumaLink::Render` or final render-domain namespace | todo | Keep consistent across source and tests. |
| `PicoLED::Test` | `LumaLink::Test` | todo | Apply to support headers and test helpers. |
| `PicoLED::Fire` | `LumaLink::Fire` | todo | Also update module manifest namespace metadata. |
| `PicoLED::RenderingJson::Detail` | `LumaLink::RenderingJson::Detail` or simplified owning namespace after policy lock | todo | Example of a currently ad hoc nested helper namespace. |

### Dependency Namespace Family

| From | To | Status | Notes |
|---|---|---|---|
| `HttpServerAdvanced::*` | canonical `lumalink::http::*` types | todo | Applies to handlers, responses, websocket types, and utility spans. |
| `httpadv::v1::*` | canonical `lumalink::http::*` or `lumalink::platform::*` types | todo | Replace by actual owning dependency namespace; do not keep aliases. |
| `httpadv::v1::platform::memory::MemoryFileSystem` | `lumalink::platform::memory::MemoryFileSystem` | todo | Required in tests and support fixtures. |
| `httpadv::v1::platform::*` | canonical `lumalink::platform::*` namespace family | todo | Applies to transport, filesystem, and memory surfaces. |

### Platform Alias To Direct-Usage Mapping

Use this table as the mechanical replacement map for the project-owned alias headers before the broader namespace rename. Each `Direct Usage` entry is the target symbol to use at call sites after alias removal.

| Header | Alias Or Imported Symbol | Direct Usage | Current Fan-Out | Replacement Notes |
|---|---|---|---|---|
| `src/platform/IByteStream.h` | `IByteSource` | `lumalink::platform::buffers::IByteSource` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `IByteSink` | `lumalink::platform::buffers::IByteSink` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `IByteChannel` | `lumalink::platform::buffers::IByteChannel` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `AvailableResult` | `lumalink::platform::buffers::AvailableResult` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `AvailableBytes` | `lumalink::platform::buffers::AvailableBytes` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `ExhaustedResult` | `lumalink::platform::buffers::ExhaustedResult` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IByteStream.h` | `LegacyAvailableFromResult` | `lumalink::platform::buffers::LegacyAvailableFromResult` | removed | Wrapper header deleted because there were no repo-owned consumers outside the header itself. |
| `src/platform/IFileSystem.h` | `FileOpenMode` | `lumalink::platform::filesystem::FileOpenMode` | high fan-out in `src`, `modules`, and `test` | Most common immediate replacement is enum access such as `FileOpenMode::Read` and `FileOpenMode::Write`. |
| `src/platform/IFileSystem.h` | `IFile` | `lumalink::platform::filesystem::IFile` | currently low or no direct repo usage | Keep in the mapping so new call sites do not reintroduce the alias. |
| `src/platform/IFileSystem.h` | `FileHandle` | `lumalink::platform::filesystem::FileHandle` | high fan-out in managers and tests | Common replacement at local variables returned from `filesystem.open(...)`. |
| `src/platform/IFileSystem.h` | `IFileSystem` | `lumalink::platform::filesystem::IFileSystem` | high fan-out in app, kernel, modules, and tests | High-risk replacement because it appears in constructor signatures, members, service lookup, and fixtures. |
| `src/platform/IFileSystem.h` | `DirectoryEntry` | `lumalink::platform::filesystem::DirectoryEntry` | medium fan-out in storage managers | Mostly used in directory iteration callbacks. |
| `src/platform/IFileSystem.h` | `DirectoryEntryCallback` | `lumalink::platform::filesystem::DirectoryEntryCallback` | currently low or no direct repo usage | Keep mapped even if current call sites infer lambda types. |
| `src/platform/IHttpServer.h` | `HttpServer` | `lumalink::http::server::HttpServerBase` | medium fan-out in HTTP and web-frontend modules | Affects service-registry storage and retrieval plus member pointers. |
| `src/platform/IHttpServer.h` | `FriendlyHttpServer` | `lumalink::http::server::FriendlyWebServer<lumalink::http::server::HttpServerBase>` | medium fan-out in HTTP module and web frontend | Affects `std::unique_ptr`, `make_unique`, and `dynamic_cast` call sites. |
| `src/platform/IHttpServer.h` | `HttpServerConfig` | `lumalink::http::server::WebServerConfig` | high fan-out in HTTP route registration and render-stream wiring | Commonly appears as `registerRoutes(...)` parameter types and a service-registry pointer payload. |
| `src/platform/ITransportFactory.h` | `ITransportFactory` | `lumalink::platform::transport::ITransportFactory` | medium fan-out in HTTP and network modules | Affects service-registry lookup, module members, and factory ownership. |
| `src/platform/ITransportFactory.h` | `IServerTransport` | `lumalink::platform::transport::IServer` | wrapper-only today | No repo-owned call sites found outside the wrapper header. Replace directly if future uses appear. |
| `src/platform/ITransportFactory.h` | `IClientTransport` | `lumalink::platform::transport::IClient` | wrapper-only today | No repo-owned call sites found outside the wrapper header. Replace directly if future uses appear. |
| `src/platform/ITransportFactory.h` | `IPeerTransport` | `lumalink::platform::transport::IPeer` | wrapper-only today | No repo-owned call sites found outside the wrapper header. Replace directly if future uses appear. |
| `src/platform/ITransportFactory.h` | `PlatformTransportFactory` | `lumalink::platform::TransportFactory` | wrapper-local today | Used through `createPlatformTransportFactory()` rather than directly at call sites. |
| `src/platform/ITransportFactory.h` | `createPlatformTransportFactory()` | `std::make_unique<lumalink::platform::TransportFactory>()` or an equivalent direct construction at the owning composition root | wrapper-local today | This is a helper function rather than a type alias, but it must be removed or inlined during alias cutover. |

### Platform Alias Replacement Hotspots

These files have the highest concentration of alias usage and should be treated as the first-pass edit set when removing the wrappers.

| Alias Family | High-Value Replacement Sites |
|---|---|
| `IFileSystem` family | `src/App.h`, `src/App.cpp`, `src/kernel/ConfigurationManager.h`, `src/kernel/ConfigurationManager.cpp`, `src/kernel/PaletteCatalogStore.h`, `src/kernel/PaletteCatalogStore.cpp`, `src/kernel/PresetValueStore.h`, `src/kernel/PresetValueStore.cpp`, `modules/web_frontend/firmware/WebFrontendModule.h`, `modules/web_frontend/firmware/WebFrontendModule.cpp`, `test/support/include/HostFsFixture.h`, `test/test_native/test_a4_render_pipeline.cpp`, `test/test_native/test_a5_palette_manager.cpp`, `test/test_native/test_a5_scene_manager.cpp` |
| `IHttpServer` family | `modules/http/firmware/HttpModule.h`, `modules/http/firmware/HttpModule.cpp`, `modules/http/firmware/HttpCatalogController.h`, `modules/http/firmware/HttpCatalogController.cpp`, `modules/http/firmware/HttpOpenApiController.h`, `modules/http/firmware/HttpOpenApiController.cpp`, `modules/http/firmware/HttpPresetController.h`, `modules/http/firmware/HttpPresetController.cpp`, `modules/http/firmware/HttpRenderingMutationController.h`, `modules/http/firmware/HttpRenderingMutationController.cpp`, `modules/http/firmware/HttpRenderingReadController.h`, `modules/http/firmware/HttpRenderingReadController.cpp`, `modules/http/firmware/HttpRenderingRoutes.h`, `modules/http/firmware/HttpRenderingRoutes.cpp`, `modules/http/firmware/HttpSceneController.h`, `modules/http/firmware/HttpSceneController.cpp`, `modules/http/firmware/HttpSystemController.h`, `modules/http/firmware/HttpSystemController.cpp`, `modules/render_stream/firmware/RenderStreamModule.h`, `modules/render_stream/firmware/RenderStreamModule.cpp`, `modules/web_frontend/firmware/WebFrontendModule.h`, `modules/web_frontend/firmware/WebFrontendModule.cpp` |
| `ITransportFactory` family | `modules/http/firmware/HttpModule.h`, `modules/http/firmware/HttpModule.cpp`, `modules/network/firmware/NetworkModule.h`, `src/module/ServiceRegistry.h`, `src/platform/ITransportFactory.h` |
| `IByteStream` family | removed; no repo-owned consumers existed outside the deleted wrapper header | Future byte-stream code should use canonical `lumalink::platform::buffers::*` symbols directly. |

### LumaWave Symbol Alias Mappings

| From | To | Status | Notes |
|---|---|---|---|
| `lw::Color` | direct `lw::Rgbcw16Color` usage | todo | Remove the project-owned alias instead of renaming it to `LumaLink::Color`. |
| project-owned aliases over `lw::IPixelBus<...>` | direct `lw::IPixelBus<...>` usage | todo | Keep domain-owned wrappers only where they add behavior rather than just rename the LumaWave type. |
| project-owned aliases over LumaWave palette or sampling helper types | direct `lw::colors::*` usage | todo | Applies where local aliases merely restate the dependency type. |

### Macro And Environment Family

| From | To | Status | Notes |
|---|---|---|---|
| `LUMALINK_PLATFORM_ARDUINO` | chosen canonical `LUMALINK_PLATFORM_ARDUINO` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `LUMALINK_PLATFORM_NATIVE` | chosen canonical `LUMALINK_PLATFORM_NATIVE` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `LUMALINK_ENTRY_ARDUINO` | chosen canonical `LUMALINK_ENTRY_ARDUINO` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `LUMALINK_ENTRY_NATIVE_APP` | chosen canonical `LUMALINK_ENTRY_NATIVE_APP` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `LUMALINK_ENTRY_NATIVE_TESTS` | chosen canonical `LUMALINK_ENTRY_NATIVE_TESTS` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `LUMALINK_ENABLE_HTTP_OPENAPI` | chosen canonical `LUMALINK_ENABLE_HTTP_OPENAPI` equivalent | todo | Keep coordinated with docs and build envs. |
| `LUMALINK_PROJECT_NAME` | chosen canonical `LUMALINK_PROJECT_NAME` equivalent | todo | Identity string macro family. |
| `LUMALINK_DEVICE_NAME` | chosen canonical `LUMALINK_DEVICE_NAME` equivalent | todo | Device slug macro family. |
| `LUMALINK_BUILD_TARGET` | chosen canonical `LUMALINK_BUILD_TARGET` equivalent | todo | Tooling env var family. |
| `LUMALINK_WEB_OUT_DIR` | chosen canonical `LUMALINK_WEB_OUT_DIR` equivalent | todo | Tooling env var family. |

## Representative File To Namespace Mapping

This section maps high-value files to the namespace or symbol replacement they require.

| File | Current Namespace Or Symbol Surface | Target Namespace Or Symbol Surface | Status |
|---|---|---|---|
| `src/App.h` | `namespace PicoLED`, includes `PicoLedBuild.h` | canonical `LumaLink` root namespace and build header | todo |
| `src/App.cpp` | `namespace PicoLED`, `LUMALINK_RENDER_TASK_*` constants | canonical root namespace and macro family | todo |
| `src/main_arduino.cpp` | `PicoLED::*`, `PicoLedBuild.h` | canonical root namespace and build header | todo |
| `src/main_native.cpp` | `PicoLED::*`, `PicoLedBuild.h` | canonical root namespace and build header | todo |
| `src/platform/HttpServerAdvancedCompat.h` | `HttpServerAdvanced`, `httpadv::v1::*` aliases | remove file; use canonical dependency namespaces directly | todo |
| `src/kernel/ConfigurationManager.cpp` | `HttpServerAdvanced::span`, old compat include | direct canonical dependency includes and types | todo |
| `src/kernel/SceneManager.cpp` | old compat include | direct canonical dependency includes and types | todo |
| `test/support/include/HostFsFixture.h` | `PicoLED::Test`, old memory filesystem type | `LumaLink::Test`, canonical memory filesystem type | todo |
| `test/test_native/test_a5_scene_manager.cpp` | old compat include, `PicoLED::*`, `HttpServerAdvanced::span` | canonical project namespace and dependency types | todo |
| `tools/gen_module_list.py` | emits `namespace PicoLED` | emits canonical namespace | todo |
| `modules/fire/module.json` | `"namespace": "PicoLED::Fire"` | `"namespace": "LumaLink::Fire"` or final canonical module namespace | todo |
| `web/vite.config.ts` | `LUMALINK_WEB_OUT_DIR`, `picoled.local` | canonical env var and host target | todo |
| `modules/web_frontend/web/index.html` | `PicoLED` title and `picoled:*` metadata | canonical title and metadata prefix | todo |


## Central Fan-Out Files

These files or manifests fan out to many call sites and should be treated as first-wave rename surfaces.

| Surface | Current | Target | Status | Notes |
|---|---|---|---|---|
| `src/PicoLedBuild.h` | `PicoLedBuild.h`, `LUMALINK_*` platform or entry macros | Canonical `LumaLink` build header and macro family | todo | High fan-out across `src/`, `modules/`, and `test/`. Coordinate file rename with macro rename. |
| `src/PicoLedConfig.h` | `PicoLedConfig.h`, `LUMALINK_PROJECT_*`, `LUMALINK_DEVICE_*` | Canonical `LumaLink` config header and macro family | todo | Owns default project or device identity strings and boot-log surfaces. |
| `src/platform/HttpServerAdvancedCompat.h` | old dependency umbrella and alias seam | remove in favor of direct `LumaLinkHttp.h` or `LumaLinkPlatform.h` usage | todo | Critical no-shim cutover point. Do not replace it with a new compatibility seam. |
| `tools/gen_module_list.py` | emits `namespace PicoLED` into generated registry | emit canonical `LumaLink` namespace | todo | Regenerates `src/module/ModuleRegistry.h`. |
| `modules/*/module.json` and `docs/schemas/module.template.json` | module metadata namespace is `PicoLED` | canonical module namespace metadata | todo | Stops new generated code from reintroducing old names. |
| `pio/common.ini` | old package wiring and include paths | direct `lumalink::http` and `lumalink::platform` dependency wiring | doing | The `lumalink-platform` reference has started; full package cutover still pending. |

## Product Identity Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Product name | `PicoLED` | `LumaLink` | todo | `src/PicoLedConfig.h`, `web/index.html`, `modules/web_frontend/web/index.html`, `web/src/router/index.ts`, `web/src/shell/App.vue`, module web route titles |
| Device slug | `picoled` | chosen canonical `lumalink` slug | todo | `src/PicoLedConfig.h`, `test/test_native/test_a2_configuration_manager_roundtrip.cpp`, docs config examples |
| Local network host | `picoled.local` | chosen canonical host, likely `lumalink.local` | todo | `web/vite.config.ts`, docs examples and roadmap notes |
| Metadata prefix | `picoled:*` | chosen canonical metadata prefix | todo | `modules/web_frontend/web/index.html`, `web/src/shell/navigation.ts`, shell composable tests |
| Browser cache keys | `picoled:shell:*` | canonical `lumalink:*` cache keys | todo | `web/src/shell/composables/useGlobalLight.ts`, related tests |
| Web package name | `picoled-ui` | canonical package name | todo | `web/package.json`, `web/package-lock.json` |
| API title strings | `PicoLED HTTP API` | canonical API title | todo | `web/build-generated/http-openapi.json`, generated API consumers |

## C++ Namespace And Symbol Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Root namespace | `namespace PicoLED` | canonical `namespace LumaLink` | todo | `src/App.h`, `src/App.cpp`, most files under `src/`, `modules/`, and `test/` |
| Nested namespaces | `PicoLED::Detail`, `PicoLED::Render`, `PicoLED::Test`, other child namespaces | folder-aligned canonical `LumaLink::*` family | todo | `src/util/StaticSchemaString.h`, render files, test helpers |
| Generated module registry namespace | `namespace PicoLED` in generated registry | canonical generated namespace | todo | `src/module/ModuleRegistry.h`, generated by `tools/gen_module_list.py` |
| PowerShell helper namespace | `PicoLed.NativeBuildLocks` | canonical `LumaLink` PowerShell namespace | todo | `tools/ResolveNativeBuildLocks.ps1` |

## Build And Macro Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Platform and entry macros | `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*` | canonical `LUMALINK_*` family or chosen replacement | todo | `src/PicoLedBuild.h`, `src/App.h`, `src/main_arduino.cpp`, `src/main_native.cpp`, environment files |
| Feature macros | `LUMALINK_ENABLE_*` | canonical `LUMALINK_ENABLE_*` family or chosen replacement | todo | `src/PicoLedBuild.h`, module gating, docs, build scripts |
| Build-target env vars | `LUMALINK_BUILD_TARGET`, `LUMALINK_WEB_OUT_DIR` | canonical `LUMALINK_*` env vars if renamed | todo | `tools/build_web_ui.py`, `tools/run_web_vite.py`, `tools/module_config.py`, `tools/gen_module_list.py`, `tools/gen_web_module_aliases.py` |
| Header file names | `PicoLedBuild.h`, `PicoLedConfig.h` | canonical `LumaLink*` header names | todo | direct includes across `src/`, `modules/`, and `test/` |

## HTTP And Platform Dependency Cutover

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| HTTP library package | `pico-httpserveradvanced`, `adv-http`, old package urls or paths | canonical `lumalink::http` package | blocked | `pio/common.ini`, docs samples, generated build metadata |
| Platform package | partial old in-tree or old package references | canonical `lumalink::platform` package | doing | `pio/common.ini`, platform seams, tests |
| HTTP umbrella include | `HttpServerAdvancedCompat.h` | direct `LumaLinkHttp.h` usage | todo | `src/kernel/ConfigurationManager.cpp`, `src/kernel/SceneManager.cpp`, `modules/render_stream/firmware/*`, tests |
| Platform umbrella include | direct old internal platform headers or old namespace references | direct `LumaLinkPlatform.h` usage | todo | `src/platform/*`, platform adapters, tests |
| Internal dependency includes | `<httpadv/...>`, old platform transport or websocket headers | no internal includes in PicoLED | todo | `src/platform/HttpServerAdvancedCompat.h`, any future direct call sites |
| HTTP namespace usage | `HttpServerAdvanced::*`, `httpadv::v1::*` | canonical `lumalink::http::*` and `lumalink::platform::*` names | todo | modules `http`, `render_stream`, kernel persistence helpers, tests |

## Platform, Filesystem, And Test Fixture Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| In-memory test filesystem | `httpadv::v1::platform::memory::MemoryFileSystem` | `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h` | todo | `test/support/include/HostFsFixture.h` |
| Filesystem-dependent native tests | old fixture or old namespace usage | updated fixture and tests | todo | `test/test_native/test_a1_hardware_manager_resources.cpp`, `test/test_native/test_a2_configuration_manager_defaults.cpp`, `test/test_native/test_a2_configuration_manager_roundtrip.cpp`, `test/test_native/test_a2_preset_value_store.cpp`, `test/test_native/test_a5_scene_manager.cpp` |
| Test write helpers using old transport spans | `HttpServerAdvanced::span` | canonical dependency types via umbrella headers | todo | `test/test_native/test_a5_scene_manager.cpp` |

## Web And Frontend Rename Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| HTML titles | `PicoLED` page titles | `LumaLink` titles | todo | `web/index.html`, `modules/web_frontend/web/index.html` |
| Router titles | `PicoLED - ...` | `LumaLink - ...` | todo | `web/src/router/index.ts`, `modules/*/web/routes.ts` |
| Shell labels | `PicoLED` shell label and fallback title | `LumaLink` shell label and fallback title | todo | `web/src/shell/components/AppHeader.vue`, `web/src/shell/App.vue` |
| Dev proxy target | `picoled.local` | chosen canonical host target | todo | `web/vite.config.ts` |
| Meta tags and navigation parsing | `picoled:*` meta names | chosen canonical meta names | todo | `modules/web_frontend/web/index.html`, `web/src/shell/navigation.ts`, shell tests |

## Tooling, Generators, And Scripts

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Module registry generator | emits `PicoLED` namespace text | emit canonical namespace | todo | `tools/gen_module_list.py` |
| Web module alias generation inputs | module metadata uses `PicoLED` namespace | canonical namespace metadata | todo | `tools/gen_web_module_aliases.py`, `modules/*/module.json`, `docs/schemas/module.template.json` |
| OpenAPI fetcher user-agent | `picoled-openapi-fetcher/1.0` | canonical user-agent string | todo | `tools/fetch_runtime_openapi.py` |
| Runtime HTTP exerciser user-agent and docs | `picoled-http-exerciser/1.0`, `PicoLED HTTP API` | canonical strings | todo | `tools/exercise_runtime_http_api.py`, generated API surfaces |
| Native build lock helper namespace | `PicoLed.NativeBuildLocks` | canonical PowerShell namespace | todo | `tools/ResolveNativeBuildLocks.ps1` |

## Documentation And Generated Artifact Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Vision and usage docs | lingering `PicoLED`, old dependency names, old hostnames | canonical docs language | doing | main vision docs updated; broader docs still remain |
| Generated OpenAPI and web artifacts | `PicoLED` API titles or package names | canonical generated titles | todo | `web/build-generated/http-openapi.json` |
| Test docs | `PicoLED Test Layout` and old names | canonical names | todo | `test/README.md` |

## First-Wave Execution Order

Superseded by the explicit Phase 2 rollout order above. Keep this section aligned if later backlog work needs a shortened checklist view.

## Progress Notes

- Backlog and vision docs now describe the hard cutover and the umbrella-header-only import policy.
- A `lumalink-platform` reference has already been added in `pio/common.ini`, but full dependency replacement and source cutover are still pending.
- [test/support/include/HostFsFixture.h](../../test/support/include/HostFsFixture.h) still uses the pre-cutover in-memory filesystem type and remains a required follow-up.

## Source References

- [../task-lists/005-lumalink-rename-and-namespacing-backlog.md](../task-lists/005-lumalink-rename-and-namespacing-backlog.md)
- [../../src/PicoLedBuild.h](../../src/PicoLedBuild.h)
- [../../src/PicoLedConfig.h](../../src/PicoLedConfig.h)
- [../../src/platform/HttpServerAdvancedCompat.h](../../src/platform/HttpServerAdvancedCompat.h)
- [../../test/support/include/HostFsFixture.h](../../test/support/include/HostFsFixture.h)
- [../../tools/gen_module_list.py](../../tools/gen_module_list.py)
- [../../web/vite.config.ts](../../web/vite.config.ts)